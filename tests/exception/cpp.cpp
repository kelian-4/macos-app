#include <cstdio>
__attribute__((noinline)) static void leve() { throw 42; }
int main() {
    std::puts("avant");
    std::fflush(stdout);
    try { leve(); } catch (int v) { std::printf("rattrape %d\n", v); return 0; }
    return 1;
}
