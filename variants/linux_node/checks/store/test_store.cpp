// test_store: the saved settings without the firmware. Driven by run_test_store.sh, one process per step,
// because the proofs are about what a NEW process finds on the disk.
//   --test=write|cut|check|one|loop --gen=N     a "generation": 31 keys whose values all follow from N
//   --test=api --phase=1|2 [--wrong=1]          the interface cases (phase 2 = after a restart)
#include <Arduino.h>
#include <Preferences.h>
#include <nvs.h>
#include <port.h>

#include <stdio.h>
#include <string>
#include <unistd.h>

static int g_bad = 0;
static void ck(bool ok, const char *what) {
    if (!ok) { printf("WRONG: %s\n", what); g_bad++; }
}

// ---- generations ---------------------------------------------------------------------------------
static const int kItems = 30;
static std::string itemText(uint32_t gen, int i) { return "gen " + std::to_string(gen) + " item " + std::to_string(i); }
static void itemBlob(uint32_t gen, int i, uint8_t out[200]) { for (int n = 0; n < 200; n++) out[n] = (uint8_t)(gen + i + n); }
static std::string itemKey(int i) { return "k" + std::to_string(i); }

static void putGen(Preferences &p, uint32_t gen) {
    p.putUInt("gen", gen);
    for (int i = 0; i < kItems; i++) {
        std::string key = itemKey(i);
        uint8_t blob[200];
        if (i % 3 == 0) p.putULong64(key.c_str(), (uint64_t)gen * 1000 + i);
        else if (i % 3 == 1) p.putString(key.c_str(), itemText(gen, i).c_str());
        else { itemBlob(gen, i, blob); p.putBytes(key.c_str(), blob, sizeof blob); }
    }
}

// true when every key of the namespace is the one of generation `gen`
static bool isGen(Preferences &p, uint32_t gen) {
    bool ok = p.getUInt("gen", gen + 1) == gen;
    for (int i = 0; i < kItems; i++) {
        std::string key = itemKey(i);
        uint8_t want[200], got[200];
        if (i % 3 == 0) ok = ok && p.getULong64(key.c_str(), 0) == (uint64_t)gen * 1000 + i;
        else if (i % 3 == 1) ok = ok && itemText(gen, i) == p.getString(key.c_str(), "").c_str();
        else { itemBlob(gen, i, want); ok = ok && p.getBytes(key.c_str(), got, sizeof got) == sizeof got && !memcmp(want, got, sizeof got); }
    }
    return ok;
}

static int generations(const std::string &mode, uint32_t gen) {
    Preferences p;
    if (mode == "check" || mode == "one") {
        if (!p.begin("Gen", true)) { printf("no namespace Gen\n"); return 1; }
        if (mode == "one") gen = p.getUInt("gen", 0);
        bool ok = isGen(p, gen);
        printf("%s generation %u\n", ok ? "complete" : "NOT", (unsigned)gen);
        return ok ? 0 : 1;
    }
    if (mode == "loop") {   // write generation after generation until the script kills the process
        p.begin("Gen", false);
        gen = p.getUInt("gen", 0);
        p.end();
        for (;;) { p.begin("Gen", false); putGen(p, ++gen); p.end(); }
    }
    p.begin("Gen", false);
    putGen(p, gen);
    if (mode == "cut") _exit(0);   // the power goes before end()
    p.end();
    return 0;
}

// ---- interface cases -----------------------------------------------------------------------------
static const char kOdd[] = " line1\nline2\r back\\slash \x01 \xc3\xbc end ";   // spaces at both ends, control bytes, UTF-8

static int api(int phase, bool wrong) {
    Preferences a, b;
    uint8_t blob[300], got[300];
    char text[64];
    for (int n = 0; n < 300; n++) blob[n] = (uint8_t)(n * 7);
    nvs_stats_t st;

    if (phase == 1) {
        ck(!a.begin("Missing", true), "read-only begin of a missing namespace fails");
        ck(!a.begin("has space", false) && !a.begin("SixteenCharsLong", false), "bad namespace names fail");
        ck(a.begin("Api", false), "read-write begin makes the namespace");
        ck(!a.begin("Api", false), "a second begin on the same object fails");
        ck(a.putUChar("u8", 200) == 1 && a.putInt("i32", -5) == 4 && a.putLong64("i64", INT64_MIN) == 8, "integer puts return their size");
        ck(a.putULong64("u64", UINT64_MAX) == 8 && a.putShort("i16", -300) == 2 && a.putChar("i8", -7) == 1, "more integer sizes");
        ck(a.putString("s", "abc") == 3 && a.putString("empty", "") == 0, "putString returns the length, 0 for the empty string");
        ck(a.putString("odd", kOdd) == strlen(kOdd), "string with newline, backslash, control byte, umlaut");
        ck(a.putBytes("blob", blob, sizeof blob) == sizeof blob, "putBytes returns the length");
        ck(a.putFloat("f", 1.1f) == 4 && a.putDouble("d", 1e-300 / 3) == 8 && a.putBool("yes", true) == 1, "float, double, bool");
        ck(a.putInt("FifteenCharsKey", 1) == 4, "a key of 15 characters is stored");
        ck((a.putInt("SixteenCharsKey_", 1) == 4) == wrong && a.isKey("SixteenCharsKey_") == wrong, "a key of 16 characters is refused");
        ck(a.putInt("two words", 1) == 0 && a.putInt("", 1) == 0, "a key with a space or no key is refused");
        ck(a.getInt("nokey", 42) == 42 && a.getUInt("i32", 42) == 42 && a.getString("i32", "dflt") == "dflt", "missing key or other type gives the default");
        ck(b.begin("Api", false) && b.getInt("i32", 0) == -5, "a second object on the namespace sees the put at once");
        ck(b.putInt("fromB", 9) == 4 && a.getInt("fromB", 0) == 9, "and the other way round");
        ck(a.getBytesLength("blob") == 300 && a.getBytes("blob", got, 299) == 0 && a.getBytes("blob", got, 300) == 300 && !memcmp(blob, got, 300), "blob round trip, short buffer gives 0");
        ck(a.getString("s", text, 3) == 0 && a.getString("s", text, 4) == 4 && !strcmp(text, "abc"), "getString into a buffer counts the final 0");
        ck(a.putInt("gone", 1) == 4 && a.remove("gone") && !a.isKey("gone") && !a.remove("gone"), "remove");
        b.end();
        ck(b.begin("Api", true) && b.putInt("ro", 1) == 0 && !b.remove("s") && !b.clear() && b.getInt("i32", 0) == -5, "a read-only object reads and changes nothing");
        ck(b.freeEntries() > 0 && nvs_get_stats(NULL, &st) == ESP_OK && st.namespace_count == 1 && st.used_entries == 1 + 15
               && st.free_entries == st.total_entries - st.used_entries && b.freeEntries() == st.free_entries, "storage figures count namespaces and keys");
        b.end();
        ck(b.begin("Wiped", false) && b.putInt("x", 1) == 4 && b.clear() && !b.isKey("x"), "clear");
        b.end();
        ck(b.begin("Empty", false), "a namespace that stays empty");
        b.end();
        a.end();
    } else {
        ck(!a.begin("Missing", true), "the refused begins left nothing behind");
        ck(a.begin("Empty", true) && a.begin("Wiped", true) == false, "the empty namespace is there after the restart");
        a.end();
        ck(a.begin("Wiped", true) && !a.isKey("x"), "the cleared namespace is there and empty");
        a.end();
        ck(a.begin("Api", true), "namespace Api after the restart");
        ck(a.getUChar("u8", 0) == 200 && a.getInt("i32", 0) == -5 && a.getLong64("i64", 0) == INT64_MIN && a.getULong64("u64", 0) == UINT64_MAX
               && a.getShort("i16", 0) == -300 && a.getChar("i8", 0) == -7, "integers after the restart");
        ck(a.getString("s", "") == "abc" && a.isKey("empty") && a.getString("empty", "dflt") == "", "strings after the restart");
        ck(a.getString("odd", "") == kOdd, "the odd string after the restart, byte for byte");
        ck(a.getBytes("blob", got, 300) == 300 && !memcmp(blob, got, 300), "blob after the restart");
        ck(a.getFloat("f", 0) == 1.1f && a.getDouble("d", 0) == 1e-300 / 3 && a.getBool("yes", false), "float and double after the restart, bit for bit");
        ck(a.getInt("FifteenCharsKey", 0) == 1 && a.getInt("fromB", 0) == 9 && !a.isKey("gone") && !a.isKey("ro"), "the rest after the restart");
        ck(nvs_get_stats(NULL, &st) == ESP_OK && st.namespace_count == 3 && st.used_entries == 3 + 15, "storage figures after the restart");
        a.end();
    }
    printf("%s\n", g_bad ? "api: FAILED" : "api: all as expected");
    return g_bad ? 1 : 0;
}

int main(int argc, char **argv) {
    port_init(argc, argv);
    std::string mode = port_conf("test", "");
    if (mode == "api") return api((int)port_conf_int("phase", 1), port_conf_int("wrong", 0) != 0);
    return generations(mode, (uint32_t)port_conf_int("gen", 0));
}
