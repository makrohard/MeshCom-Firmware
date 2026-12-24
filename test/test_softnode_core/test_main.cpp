// Unit checks of the node's start: settings, seed, simulated clock (variants/linux_node/core).
// One process is one node, so this file is one start: folder with a node.conf, arguments, seed 1.
#include <unity.h>

#include <cstdio>
#include <filesystem>
#include <string>

#include "port.h"

void setUp() {}
void tearDown() {}

static void test_an_argument_wins_over_the_file() {
    TEST_ASSERT_EQUAL_STRING("argument", port_conf("both", ""));
}

static void test_the_file_gives_what_no_argument_names() {
    TEST_ASSERT_EQUAL_STRING("file", port_conf("only_file", ""));
    TEST_ASSERT_EQUAL(7, port_conf_int("number", 0));
}

static void test_an_unknown_key_gives_the_default() {
    TEST_ASSERT_EQUAL_STRING("default", port_conf("nowhere", "default"));
    TEST_ASSERT_EQUAL(-3, port_conf_int("nowhere", -3));
}

// The first numbers of seed 1, computed apart from this code (splitmix64 into xoshiro256**, upper half).
// Seed 2 would start with 0x1a28690d: a start that ignores --seed fails here.
static void test_the_seed_gives_the_same_numbers_on_every_computer() {
    TEST_ASSERT_EQUAL_HEX32(0xb3f2af6d, port_random_u32());
    TEST_ASSERT_EQUAL_HEX32(0x853b5596, port_random_u32());
    TEST_ASSERT_EQUAL_HEX32(0x92f89756, port_random_u32());
}

static void test_simulated_time_moves_one_microsecond_per_reading() {
    TEST_ASSERT_EQUAL(1, port_clock_is_sim());
    uint64_t first = port_now_us();
    TEST_ASSERT_EQUAL_UINT64(first + 1, port_now_us());
}

static void test_simulated_wall_time_starts_at_the_given_second() {
    TEST_ASSERT_EQUAL_INT64(1767225600, port_wall_us() / 1000000);  // 2026-01-01T00:00:00Z, the default
}

int main() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "test_softnode_core";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    if (FILE *f = fopen((dir / "node.conf").c_str(), "w")) {
        fputs("# a comment\nboth=file\nonly_file=file\nnumber=7\n", f);
        fclose(f);
    }
    std::string dir_arg = "--dir=" + dir.string();
    char program[] = "test", clock[] = "--clock=sim", seed[] = "--seed=1", both[] = "--both=argument";
    char *argv[] = {program, dir_arg.data(), clock, seed, both};
    port_init(5, argv);

    UNITY_BEGIN();
    RUN_TEST(test_an_argument_wins_over_the_file);
    RUN_TEST(test_the_file_gives_what_no_argument_names);
    RUN_TEST(test_an_unknown_key_gives_the_default);
    RUN_TEST(test_the_seed_gives_the_same_numbers_on_every_computer);
    RUN_TEST(test_simulated_time_moves_one_microsecond_per_reading);
    RUN_TEST(test_simulated_wall_time_starts_at_the_given_second);
    int failed = UNITY_END();
    std::filesystem::remove_all(dir);
    return failed;
}
