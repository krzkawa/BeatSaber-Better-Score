#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>
struct Test {
    char const* name;
    std::function<void()> run;
};
inline std::vector<Test>& tests() {
    static std::vector<Test> all;
    return all;
}
inline int failures = 0;
inline int checks = 0;
struct AddTest {
    AddTest(char const* name, std::function<void()> run) { tests().push_back({name, std::move(run)}); }
};
#define CAT2(a, b) a##b
#define CAT(a, b) CAT2(a, b)
#define TEST(name) \
    static void CAT(test_, __LINE__)(); \
    static AddTest CAT(add_, __LINE__)(name, CAT(test_, __LINE__)); \
    static void CAT(test_, __LINE__)()
#define CHECK(cond) \
    do { \
        checks++; \
        if (!(cond)) { \
            if (failures++ < 20) \
                std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)
#define CHECK_EQ(a, b) \
    do { \
        checks++; \
        auto va = (a); \
        auto vb = (b); \
        if (!(va == vb)) { \
            if (failures++ < 20) \
                std::printf("  FAIL %s:%d: %s == %s (%.17g vs %.17g)\n", __FILE__, __LINE__, #a, #b, double(va), double(vb)); \
        } \
    } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::abs(double(a) - double(b)) <= (eps))
int main() {
    for (auto& t : tests()) {
        int before = failures;
        t.run();
        std::printf("%s %s\n", failures == before ? "ok  " : "FAIL", t.name);
    }
    std::printf("%zu tests, %d checks, %d failures\n", tests().size(), checks, failures);
    return failures ? 1 : 0;
}
