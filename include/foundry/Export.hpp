#pragma once

/// Marks what the runtime's library exports to mods: its classes and functions that are
/// defined out of line. Everything else in it stays hidden.
#if defined(_WIN32)
#if defined(FOUNDRY_BUILDING)
#define FOUNDRY_API __declspec(dllexport)
#else
#define FOUNDRY_API __declspec(dllimport)
#endif
#else
#define FOUNDRY_API __attribute__((visibility("default")))
#endif
