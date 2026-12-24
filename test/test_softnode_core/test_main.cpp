// Unit checks of the node's start: settings, seed, simulated clock, hang guard (variants/linux_node/core).
// One process is one node, so this file is one start: folder with a node.conf, arguments, seed 1.
// A check that needs a node of its own starts this program again with --scene=<name> (see scene()).
#include <unity.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../../variants/linux_node/checks/unit_child.h"
#include "esp_task_wdt.h"
#include "port.h"

static std::filesystem::path g_dir;  // this run's folder

void setUp() {}
void tearDown() { unit_child::end_all(); }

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

// ---- the hang guard: every check is a node of its own ---------------------------------------------
// Real seconds of a scene are counted with the PC's clock: test code, and a task that spins has no other.
static bool scene_over() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::steady_clock::now() - start >= std::chrono::seconds(port_conf_int("for_s", 0));
}

static void spinner(void *) {  // never waits; ends the node with 0 when the scene is over
    while (!scene_over())
        if (port_conf_int("feed", 0)) esp_task_wdt_reset();
    _exit(0);
}

static void taker_of_turns(void *) {
    while (!scene_over()) port_yield();
    _exit(0);
}

// The node of a check: spin = one task never waits; turns = two tasks only hand the baton to each other;
// sleep = every task sleeps. It ends with 0 after --for_s real seconds, unless the guard ends it before.
static int scene(int argc, char **argv) {
    port_init(argc, argv);
    port_sched_start("main");
    std::string name = port_conf("scene", "");
    if (name == "spin") port_task_create(spinner, nullptr, "spinner", 2);
    if (name == "turns") {
        port_task_create(taker_of_turns, nullptr, "other", 1);
        taker_of_turns(nullptr);
    }
    port_sleep_us((uint64_t)port_conf_int("for_s", 0) * 1000000);  // spin: the spinner never lets this end
    _exit(0);
}

// Starts a node with a scene and waits for its end. Returns its exit code; its stderr is <folder>/err.
static int node(const char *folder, std::vector<std::string> args) {
    std::filesystem::path dir = g_dir / folder;
    std::filesystem::create_directories(dir);
    args.insert(args.begin(), {"test", "--dir=" + dir.string(), "--seed=1"});
    return unit_child::run([&] {
        std::vector<char *> argv;
        for (std::string &arg : args) argv.push_back(arg.data());
        argv.push_back(nullptr);
        if (freopen((dir / "err").c_str(), "w", stderr)) execv("/proc/self/exe", argv.data());
        return 98;
    });
}

static void test_a_task_that_never_waits_ends_the_node_with_70_and_its_name() {
    TEST_ASSERT_EQUAL(70, node("hang1", {"--scene=spin", "--for_s=20", "--hang_s=1"}));
    std::ifstream err(g_dir / "hang1" / "err");
    std::string said((std::istreambuf_iterator<char>(err)), std::istreambuf_iterator<char>());
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(said.c_str(), "task spinner has not let go for 1 s"), said.c_str());
}

static void test_a_task_that_feeds_the_watchdog_is_alive() {
    TEST_ASSERT_EQUAL(0, node("hang2", {"--scene=spin", "--for_s=5", "--hang_s=2", "--feed=1"}));
}

static void test_a_node_whose_tasks_all_sleep_is_alive() {
    TEST_ASSERT_EQUAL(0, node("hang3", {"--scene=sleep", "--for_s=5", "--hang_s=2"}));
}

static void test_hang_s_0_is_no_guard() {
    TEST_ASSERT_EQUAL(0, node("hang4", {"--scene=spin", "--for_s=3", "--hang_s=0"}));
}

static void test_a_simulated_clock_has_no_guard() {
    TEST_ASSERT_EQUAL(0, node("hang5", {"--scene=spin", "--for_s=3", "--hang_s=1", "--clock=sim"}));
}

static void test_tasks_that_only_take_turns_are_alive() {
    TEST_ASSERT_EQUAL(0, node("hang6", {"--scene=turns", "--for_s=5", "--hang_s=2"}));
}

int main(int argc, char **args) {
    for (int i = 1; i < argc; i++)
        if (!strncmp(args[i], "--scene=", 8)) return scene(argc, args);
    std::filesystem::path dir = g_dir = std::filesystem::temp_directory_path() / "test_softnode_core";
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
    RUN_TEST(test_a_task_that_never_waits_ends_the_node_with_70_and_its_name);
    RUN_TEST(test_a_task_that_feeds_the_watchdog_is_alive);
    RUN_TEST(test_a_node_whose_tasks_all_sleep_is_alive);
    RUN_TEST(test_hang_s_0_is_no_guard);
    RUN_TEST(test_a_simulated_clock_has_no_guard);
    RUN_TEST(test_tasks_that_only_take_turns_are_alive);
    int failed = UNITY_END();
    std::filesystem::remove_all(dir);
    return failed;
}
