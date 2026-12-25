// Work for the processor designs: sorting, CRC, matrix multiplication, a prime sieve, a linked list, division and text.
// Address 0x90000000 gives the number of passes, 0x90000004 prints a character, 0x90000008 ends the simulation.
typedef unsigned int u32;
#define IO(a) (*(volatile u32 *)(0x90000000u + (a)))
#ifndef N
#define N 1024
#endif
struct node { struct node *next; u32 value; };
static u32 numbers[N], a[16][16], b[16][16], c[16][16];
static unsigned char sieve[4 * N], text[256];
static struct node nodes[N];

__asm__(".section .init\n.globl _start\n_start: j 1f\n.org 0x80\nj 1f\n1: la sp, __stack\nla t0, __bss_start\n"
        "la t1, __bss_end\n2: bgeu t0, t1, 3f\nsw zero, 0(t0)\naddi t0, t0, 4\nj 2b\n3: call main\n4: j 4b\n.text");

void *memset(void *p, int v, unsigned n) { unsigned char *d = p; while (n--) *d++ = v; return p; }
void *memcpy(void *p, const void *q, unsigned n) { unsigned char *d = p; const unsigned char *s = q; while (n--) *d++ = *s++; return p; }
static void put(const char *s) { while (*s) IO(4) = *s++; }
static void hex(u32 v) { for (int i = 28; i >= 0; i -= 4) IO(4) = "0123456789abcdef"[(v >> i) & 15]; }
static u32 seed = 12345;
static u32 random_(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static void sort(u32 *v, int lo, int hi) {
    while (lo < hi) {
        u32 pivot = v[(lo + hi) / 2];
        int i = lo, j = hi;
        while (i <= j) {
            while (v[i] < pivot) i++;
            while (v[j] > pivot) j--;
            if (i <= j) { u32 t = v[i]; v[i++] = v[j]; v[j--] = t; }
        }
        if (j - lo < hi - i) { sort(v, lo, j); lo = i; } else { sort(v, i, hi); hi = j; }
    }
}
static u32 crc(const unsigned char *p, int n) {
    u32 r = ~0u;
    while (n--) { r ^= *p++; for (int k = 0; k < 8; k++) r = (r >> 1) ^ (0xedb88320u & -(r & 1)); }
    return ~r;
}
int main(void) {
    u32 passes = IO(0), sum = 0;
    for (u32 pass = 0; pass < passes; pass++) {
        for (int i = 0; i < N; i++) numbers[i] = random_();
        sort(numbers, 0, N - 1);
        for (int i = 1; i < N; i++) if (numbers[i - 1] > numbers[i]) put("not sorted\n");
        sum ^= crc((unsigned char *)numbers, 512);
        for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) { a[i][j] = random_() >> 16; b[i][j] = i * j + pass; }
        for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) {
            u32 t = 0;
            for (int k = 0; k < 16; k++) t += a[i][k] * b[k][j];
            c[i][j] = t;
        }
        sum += c[pass & 15][3];
        memset(sieve, 1, sizeof sieve);
        u32 primes = 0;
        for (u32 i = 2; i < sizeof sieve; i++) if (sieve[i]) { primes++; for (u32 j = i * i; j < sizeof sieve; j += i) sieve[j] = 0; }
        sum = sum * 31 + primes;
        struct node *head = 0;
        for (u32 i = 0; i < N; i++) { struct node *n = &nodes[(i * 389) % N]; n->value = numbers[i]; n->next = head; head = n; }
        for (struct node *n = head; n; n = n->next) sum = (sum << 1 | sum >> 31) ^ n->value;
        for (int i = 0; i < 64; i++) sum += numbers[i] / (numbers[i + 64] % 1000 + 1);
        for (int i = 0; i < 255; i++) text[i] = 'a' + (sum + i * 7) % 26;
        for (int i = 0; i < 255; i++) sum += text[i] * i;
    }
    put("checksum "); hex(sum); put("\n");
    IO(8) = 1;
    for (;;);
}
