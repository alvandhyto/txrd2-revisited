// Minimal printf-style logging. Kept dependency-free so the disc tools build anywhere.
#pragma once

#include <cstdio>

#define TXRD2R_LOG_INFO(...)                                                                                          \
    do {                                                                                                               \
        std::fprintf(stderr, "[info] ");                                                                               \
        std::fprintf(stderr, __VA_ARGS__);                                                                             \
        std::fputc('\n', stderr);                                                                                      \
    } while (0)

#define TXRD2R_LOG_ERROR(...)                                                                                         \
    do {                                                                                                               \
        std::fprintf(stderr, "[error] ");                                                                              \
        std::fprintf(stderr, __VA_ARGS__);                                                                             \
        std::fputc('\n', stderr);                                                                                      \
    } while (0)
