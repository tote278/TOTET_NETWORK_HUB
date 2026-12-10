"""Compare the candidate cooperative PBKDF2 to Python's standard library on the host."""
import ctypes as c
import hashlib
import hmac
import sys


def main(library):
    kdf = c.CDLL(library).password_kdf_sha256
    byte_pointer = c.POINTER(c.c_uint8)
    mac_type = c.CFUNCTYPE(c.c_bool, c.c_void_p, byte_pointer, c.c_size_t, byte_pointer)
    yield_type = c.CFUNCTYPE(None)
    kdf.argtypes = [byte_pointer, c.c_uint32, mac_type, c.c_void_p, yield_type, byte_pointer]
    kdf.restype = c.c_bool
    password = b"TOTET-host-vector-only"
    salt = bytes(range(16))
    calls = []

    @mac_type
    def mac(_context, data, size, output):
        c.memmove(output, hmac.digest(password, c.string_at(data, size), "sha256"), 32)
        return True

    @yield_type
    def yield_cpu():
        calls.append(1)

    for rounds in (1, 2, 4097, 120000):
        calls.clear()
        result = (c.c_uint8 * 32)()
        assert kdf((c.c_uint8 * 16).from_buffer_copy(salt), rounds, mac, None, yield_cpu, result)
        assert bytes(result) == hashlib.pbkdf2_hmac("sha256", password, salt, rounds)
        assert len(calls) == (rounds - 1) // 1024

    @mac_type
    def fail_after_one(_context, _data, size, output):
        c.memset(output, 0x1F, 32)
        return size == 20

    assert not kdf((c.c_uint8 * 16).from_buffer_copy(salt), 2, fail_after_one, None, yield_cpu, result)
    assert bytes(result) == bytes(32)
    print("PASS cooperative PBKDF2-HMAC-SHA256 vectors including 120000 rounds and failure cleanup")


if __name__ == "__main__":
    main(sys.argv[1])
