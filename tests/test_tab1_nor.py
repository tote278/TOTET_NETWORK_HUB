import unittest

from scripts.benchmark_ab_storage import bundle
from scripts.tab1_nor import MemoryNor, PowerLoss, SlotJournal


class Tab1NorTests(unittest.TestCase):
    def setUp(self):
        self.old = bundle({"old.example.com": 1})
        self.new = bundle({"new.example.com": 2, "other.example.com": 1})
        self.flash = MemoryNor(8192 * 2 + 4096 * 2)
        self.journal = SlotJournal(self.flash, 8192)
        self.journal.install(self.old)

    def test_interrupted_install_preserves_previous_committed_slot(self):
        for stage in ("metadata_erased", "data_erased", "data_programmed", "verified", "header_programmed"):
            with self.subTest(stage=stage):
                with self.assertRaises(PowerLoss):
                    self.journal.install(self.new, cut_after=stage)
                recovered = SlotJournal(self.flash, 8192)
                self.assertEqual(recovered.read_active(), self.old)

    def test_torn_commit_marker_and_crc_corruption_fall_back(self):
        with self.assertRaises(PowerLoss):
            self.journal.install(self.new, cut_after="torn_marker")
        self.assertEqual(self.journal.read_active(), self.old)
        commit = self.journal.install(self.new)
        self.assertEqual(self.journal.read_active(), self.new)
        self.flash.program(commit.data_offset, b"\0")
        self.assertEqual(self.journal.read_active(), self.old)

    def test_invalid_bundle_never_erases_a_slot(self):
        with self.assertRaises(ValueError):
            self.journal.install(b"not TAB1")
        self.assertEqual(self.journal.read_active(), self.old)

    def test_plain_nor_requires_sector_erase_to_set_bits(self):
        self.flash.program(123, b"\0")
        with self.assertRaises(ValueError):
            self.flash.program(123, b"\xff")

    def test_partial_payload_program_is_not_a_commit(self):
        class InterruptedNor(MemoryNor):
            interrupt_offset = None

            def program(self, offset, data):
                if offset == self.interrupt_offset:
                    super().program(offset, data[:len(data) // 2])
                    raise PowerLoss("torn payload page")
                super().program(offset, data)

        flash = InterruptedNor(8192 * 2 + 4096 * 2)
        journal = SlotJournal(flash, 8192)
        first = journal.install(self.old)
        flash.interrupt_offset = first.data_offset + 8192
        with self.assertRaises(PowerLoss):
            journal.install(self.new)
        self.assertEqual(SlotJournal(flash, 8192).read_active(), self.old)
