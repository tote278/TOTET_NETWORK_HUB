"""Host prototype for a TAB1 journal over a sector-addressed NOR adapter."""
import hashlib
import struct
import zlib
from dataclasses import dataclass
from typing import Protocol

from scripts.benchmark_ab_storage import shard_ranges
from scripts.build_blocklist import decode


HEADER = struct.Struct(">4sQI32s")
CRC = struct.Struct(">I")
COMMITTED = b"\0\0\0\0"


class PowerLoss(Exception):
    pass


class Nor(Protocol):
    capacity: int
    sector_size: int

    def read(self, offset: int, size: int) -> bytes: ...
    def erase_sector(self, offset: int) -> None: ...
    def program(self, offset: int, data: bytes) -> None: ...


class MemoryNor:
    """Fault-injection backend. It enforces erase alignment and one-way program bits."""

    def __init__(self, capacity, sector_size=4096):
        if capacity <= 0 or sector_size <= 0 or capacity % sector_size:
            raise ValueError("unaligned NOR capacity")
        self.capacity = capacity
        self.sector_size = sector_size
        self._data = bytearray(b"\xff") * capacity
        self.erases = 0

    def _range(self, offset, size):
        if offset < 0 or size < 0 or offset + size > self.capacity:
            raise ValueError("outside NOR")
        return slice(offset, offset + size)

    def read(self, offset, size):
        return bytes(self._data[self._range(offset, size)])

    def erase_sector(self, offset):
        if offset % self.sector_size:
            raise ValueError("unaligned sector erase")
        self._data[self._range(offset, self.sector_size)] = b"\xff" * self.sector_size
        self.erases += 1

    def program(self, offset, data):
        span = self._range(offset, len(data))
        if any(previous & new != new for previous, new in zip(self._data[span], data)):
            raise ValueError("NOR programming would set a bit")
        self._data[span] = data


@dataclass(frozen=True)
class Commit:
    generation: int
    slot: int
    data_offset: int
    length: int


class SlotJournal:
    def __init__(self, nor: Nor, slot_capacity: int):
        self.nor = nor
        self.sector = nor.sector_size
        if (self.sector < HEADER.size + CRC.size + len(COMMITTED) or slot_capacity <= 0 or
                slot_capacity % self.sector or 2 * (self.sector + slot_capacity) > nor.capacity):
            raise ValueError("invalid TAB1 layout")
        self.slot_capacity = slot_capacity

    def _data_offset(self, slot):
        return 2 * self.sector + slot * self.slot_capacity

    def recover(self):
        active = None
        for slot in range(2):
            record = self.nor.read(slot * self.sector, HEADER.size + CRC.size + len(COMMITTED))
            header, recorded_crc, marker = record[:HEADER.size], record[HEADER.size:-4], record[-4:]
            if marker != COMMITTED or CRC.unpack(recorded_crc)[0] != zlib.crc32(header):
                continue
            magic, generation, length, sha256 = HEADER.unpack(header)
            if magic != b"TABM" or not generation or not 0 < length <= self.slot_capacity:
                continue
            offset = self._data_offset(slot)
            if hashlib.sha256(self.nor.read(offset, length)).digest() != sha256:
                continue
            if active is None or generation > active.generation:
                active = Commit(generation, slot, offset, length)
        return active

    def read_active(self):
        active = self.recover()
        return None if active is None else self.nor.read(active.data_offset, active.length)

    def install(self, payload, cut_after=None):
        if not 0 < len(payload) <= self.slot_capacity:
            raise ValueError("TAB1 payload size")
        # Validate ordering, shard boundaries, and all shard CRCs before the inactive slot is touched.
        try:
            for start, end in shard_ranges(payload):
                decode(payload[start:end])
        except (ValueError, struct.error) as error:
            raise ValueError("invalid TAB1 bundle") from error

        def checkpoint(stage):
            if cut_after == stage:
                raise PowerLoss(stage)

        old = self.recover()
        slot = 0 if old is None else 1 - old.slot
        generation = 1 if old is None else old.generation + 1
        if generation >= 1 << 64:
            raise ValueError("TAB1 generation exhausted")
        target = self._data_offset(slot)
        metadata = slot * self.sector
        self.nor.erase_sector(metadata)
        checkpoint("metadata_erased")
        for index in range(0, len(payload), self.sector):
            self.nor.erase_sector(target + index)
        checkpoint("data_erased")
        for index in range(0, len(payload), self.sector):
            self.nor.program(target + index, payload[index:index + self.sector])
            checkpoint("data_programmed")
        sha256 = hashlib.sha256(payload).digest()
        if hashlib.sha256(self.nor.read(target, len(payload))).digest() != sha256:
            raise ValueError("TAB1 readback mismatch")
        checkpoint("verified")
        header = HEADER.pack(b"TABM", generation, len(payload), sha256)
        self.nor.program(metadata, header + CRC.pack(zlib.crc32(header)))
        checkpoint("header_programmed")
        if cut_after == "torn_marker":
            self.nor.program(metadata + HEADER.size + CRC.size, COMMITTED[:2])
            raise PowerLoss("torn_marker")
        self.nor.program(metadata + HEADER.size + CRC.size, COMMITTED)
        return Commit(generation, slot, target, len(payload))
