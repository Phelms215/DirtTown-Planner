#pragma once
#include <cstdio>
inline int bad = 0, good = 0;
#define CHECK(x) do { if (x) good++; else { bad++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)
inline int Done() { printf("%d ok, %d failed\n", good, bad); return bad != 0; }
