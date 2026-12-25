// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct Test { const char* name; std::function<void()> body; };
inline std::vector<Test>& tests() { static std::vector<Test> t; return t; }
inline int& failures() { static int n = 0; return n; }
struct AddTest { AddTest(const char* n, std::function<void()> b) { tests().push_back({n, std::move(b)}); } };

#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
#define TEST(name) static void JOIN(test, __LINE__)(); static AddTest JOIN(add, __LINE__)(name, JOIN(test, __LINE__)); static void JOIN(test, __LINE__)()
#define CHECK(x) do { if (!(x)) { std::printf("    %s:%d: %s\n", __FILE__, __LINE__, #x); failures()++; } } while (0)
