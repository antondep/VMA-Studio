#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <set>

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
    int n = sizeof(arr) / sizeof(arr[0]);              // 514
    int real[10];
    int m = sizeof(real) / sizeof(real[0]);            // OK
    real[10] = 0;                                      // 557
    int *end = &real[10];                              // OK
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
    if ((a = 3)) {}                                    // OK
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
    while (*p++);                                      // OK
    for (int i = 0; i < n; ++i)
    {
        j += i;
        break;                                         // 612
    }
    for (int i = 0; i < n; ++i)
    {
        if (i == 2) continue;
        break;                                         // OK 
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
    case 2:                                            // 796
        r = 2;
        break;
    case 3:
    case 4:                                            // OK 
        r = 4;
        [[fallthrough]];
    case 5:                                            // OK
        return 5;
    case 6:
        if (r) break; else return 0;
    case 7:                                            // OK
        exit(1);
    default:                                           // OK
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
    x = x + 1;                                         // OK 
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

int throws(int a)                                      // OK
{
    throw a;
}

void overwritten(int count, int &out)
{
    count = 10;                                        // 763
    out = count;                                       // OK
}

void declarations()
{
    int x = x + 1;                                     // 573
    void *self = &self;                                // OK 
    int size = sizeof(size);                           // OK 
    (void)x; (void)self; (void)size;
}

// ───────────── exceptions ─────────────
struct BadDtor
{
    ~BadDtor()
    {
        throw std::runtime_error("boom"); // 801
    }
};

void noexceptThrow() noexcept
{
    throw std::runtime_error("boom"); // 801
}

void normalThrow() // OK
{
    throw std::runtime_error("ok");
}

void exceptions()
{
    try
    {
        normalThrow();
    }
    catch (std::runtime_error e) // 802
    {
        std::cout << e.what() << "\n";
    }

    try
    {
        normalThrow();
    }
    catch (const std::exception &e) // OK
    {
        (void)e;
    }

    try
    {
        normalThrow();
    }
    catch (...)
    {
    } // 803

    try
    {
        normalThrow();
    }
    catch (const std::exception &e)
    {
        std::cout << e.what() << "\n";
    }
    catch (const std::runtime_error &e) // 804
    {
        std::cout << e.what() << "\n";
    }

    try
    {
        normalThrow();
    }
    catch (...)
    {
        std::cout << "all\n";
    }
    catch (const std::exception &e) // 804
    {
        (void)e;
    }

    try
    {
        normalThrow();
    }
    catch (const std::runtime_error &e) // OK
    {
        std::cout << e.what() << "\n";
    }
    catch (const std::exception &e) // OK
    {
        std::cout << e.what() << "\n";
    }
}

// ───────────── containers ─────────────
void containers()
{
    std::vector<int> v{1, 2, 3};

    if (v.size() == 0)
    {
    } // 811
    if (v.size() > 0)
    {
    } // 811
    if (0 != v.size())
    {
    } // 811
    if (v.empty())
    {
    } // OK

    for (int x : v)
    {
        if (x == 2)
            v.push_back(4); // 812
    }

    for (int x : v)
    {
        std::cout << x << std::endl; // 813
    }

    for (int x : v)
    {
        std::cout << x << '\n'; // OK
    }

    std::map<int, std::string> m{{1, "a"}, {2, "b"}};
    auto it1 = std::find(m.begin(), m.end(), std::pair<const int, std::string>(1, "a")); // 814
    auto it2 = m.find(1);                                                                // OK

    std::set<int> s{1, 2, 3};
    auto it3 = std::find(s.begin(), s.end(), 2); // 814
    auto it4 = s.find(2);                        // OK

    (void)it1;
    (void)it2;
    (void)it3;
    (void)it4;
}

// ───────────── types ─────────────
void types(int s, unsigned u, long long big, double d1, double d2)
{
    if (s < u)
    {
    } // 547
    if (u < 10)
    {
    } // OK 

    int truncated = d1;                      // 901
    int narrowed = big;                      // 901
    int explicitCast = static_cast<int>(d1); // OK

    int cstyle = (int)d1; // 902
    (void)cstyle;         // OK 

    if (d1 == d2)
    {
    } // 550
    if (std::abs(d1 - d2) < 1e-9)
    {
    } // OK

    (void)truncated;
    (void)narrowed;
    (void)explicitCast;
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
    exceptions();
    containers();
    types(-1, 5u, 10000000000LL, 3.14, 3.14);
    (void)noexceptThrow;
    BadDtor bd;
    (void)bd;
    (void)noReturn; (void)throws;
    return 0;
}