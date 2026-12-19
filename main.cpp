#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

// Every block below contains one bug for a rule (marked with its number)
// and, where useful, a correct version that must NOT be reported (marked OK).

// ───────────── expressions ─────────────
void expressions(int a, int b, int x, int *ptr, int arr[])
{
    int diff = b - b;                                  // 501
    a = a;                                             // 570
    if (a & 1 == 0) {}                                 // 502
    if ((a & 1) == 0) {}                               // OK
    if (x == 1 && x == 2) {}                           // 606
    int q = a / 0;                                     // 609
    q %= 0;                                            // 609
    double half = a / b;                               // 636
    double fine = static_cast<double>(a) / b;          // OK
    int n = sizeof(arr) / sizeof(arr[0]);              // 514 (arr is a pointer here)
    int real[10];
    int m = sizeof(real) / sizeof(real[0]);            // OK
    real[10] = 0;                                      // 557
    int *end = &real[10];                              // OK (end pointer)
    int big = 1 << 32;                                 // 610
    int ok = 1 << 31;                                  // OK
    (void)diff; (void)q; (void)half; (void)fine; (void)n; (void)m; (void)ptr;
    (void)end; (void)big; (void)ok;
}

// ───────────── conditions ─────────────
void conditions(int a, int x)
{
    if (x == 1) {
    } else if (x == 2) {
    } else if (x == 1) {                               // 517
    }

    if (x)                                             // 523
    {
        x = 42;
    }
    else
    {
        x = 42;
    }

    if (a && true) {}                                  // 560
    if (a = 3) {}                                      // 593
    if ((a = 3)) {}                                    // OK (intentional)
    if (x > 10);                                       // 529
        x = 0;
}

// ───────────── loops ─────────────
void loops(int n)
{
    int j = 0;
    for (int i = 0; i < 10; ++j) {}                    // 533
    for (int i = 0; n > i; ++i) {}                     // OK
    for (int i = 0; i > 10; ++i) {}                    // 534 + 654
    for (int i = 10; i < 5; ++i) {}                    // 654
    for (unsigned int i = 10; i >= 0; --i) {}          // 621
    for (int i = 0; i < n; ++i);                       // 529
    {
        j++;
    }
    unsigned u = 5;
    while (u >= 0) { u--; }                            // 621
    while (j = n) { break; }                           // 593 + 612
    const char *p = "abc";
    while (*p++);                                      // OK (common idiom)
    for (int i = 0; i < n; ++i)
    {
        j += i;
        break;                                         // 612
    }
    for (int i = 0; i < n; ++i)
    {
        if (i == 2) continue;
        break;                                         // OK (continue may skip it)
    }
}

// ───────────── switch ─────────────
int switches(int x)
{
    int r = 0;
    switch (x)
    {
        r = -1;                                        // 622
    case 1:
        r = 1;
    case 2:                                            // 796 (case 1 falls through)
        r = 2;
        break;
    case 3:
    case 4:                                            // OK (empty case 3)
        r = 4;
        [[fallthrough]];
    case 5:                                            // OK (explicit fallthrough)
        return 5;
    case 6:
        if (r) break; else return 0;
    case 7:                                            // OK (both branches leave)
        exit(1);
    default:                                           // OK (exit never returns)
        r = 0;
    }
    return r;
}

// ───────────── statements ─────────────
void statements(int a, int b, std::vector<int> &v)
{
    int x = 0;
    x = a;
    x = b;                                             // 519
    x = x + 1;                                         // OK (uses previous value)
    v.empty();                                         // 530
    std::remove(v.begin(), v.end(), 0);                // 530
    v.erase(std::remove(v.begin(), v.end(), 0), v.end()); // OK
    a == b;                                            // 607
    (void)x;
}

// ───────────── memory ─────────────
void memory(char *dst, const char *src)
{
    char buf[16];
    memset(buf, sizeof(buf), 0);                       // 575
    memset(buf, 0, sizeof(buf));                       // OK
    memcpy(dst, src, sizeof(dst));                     // 579
    int *arr = new int[10];
    delete arr;                                        // 611
    int *one = new int(5);
    delete[] one;                                      // 611
    int *fine = new int[3];
    delete[] fine;                                     // OK
}

// ───────────── declarations ─────────────
int noReturn(int a)                                    // 591
{
    a++;
}

int throws(int a)                                      // OK (ends with throw)
{
    throw a;
}

void overwritten(int count, int &out)
{
    count = 10;                                        // 763
    out = count;                                       // OK (out is a reference)
}

void declarations()
{
    int x = x + 1;                                     // 573
    void *self = &self;                                // OK (address only)
    int size = sizeof(size);                           // OK (sizeof only)
    (void)x; (void)self; (void)size;
}

int main()
{
    int arr[3] = {1, 2, 3};
    expressions(5, 5, 1, arr, arr);
    conditions(1, 1);
    loops(3);
    std::cout << switches(1) << std::endl;
    declarations();
    std::vector<int> v{1, 0, 2};
    statements(1, 2, v);
    char dst[16];
    memory(dst, "hello");
    int out = 0;
    overwritten(1, out);
    (void)noReturn; (void)throws;
    return 0;
}