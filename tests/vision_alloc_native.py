"""Verify the same task-local C++ allocation guard used when loading an ESP-DL graph."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "components/vision/engine.cpp").read_text()
guard = source[source.index("static thread_local bool building_model"):source.index("static int active;")]
stub = """
#include <cassert>
#include <cstdlib>
#include <thread>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
static thread_local int external_calls;
static bool fail;
static void *heap_caps_malloc(size_t n, int caps) {
    assert(caps == 3 && n > 0);
    external_calls++;
    return fail ? nullptr : malloc(n);
}
extern "C" void *__real__Znwj(size_t size) { return malloc(size); }
"""
main = """
int main() {
    free(__wrap__Znwj(10));
    assert(external_calls == 0);
    {
        ModelAllocationScope scope;
        free(__wrap__Znwj(0));
        assert(external_calls == 1);
        std::thread other([] { free(__wrap__Znwj(50)); assert(external_calls == 0); });
        other.join();
        fail = true;
        void *fallback = __wrap__Znwj(16);
        assert(fallback && external_calls == 2);
        free(fallback);
    }
    free(__wrap__Znwj(50));
    assert(external_calls == 2);
}
"""
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / "alloc"
    subprocess.run(["c++", "-pthread", "-std=c++17", "-Wall", "-Werror", "-x", "c++", "-", "-o", str(binary)],
                   input=stub + guard + main, text=True, check=True)
    subprocess.run([binary], check=True)
print("PASS model allocation scope, task isolation and fallback")
