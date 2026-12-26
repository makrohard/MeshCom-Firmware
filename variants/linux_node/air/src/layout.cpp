#include "layout.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

namespace air {

namespace {

bool valid_name(const std::string& s) {
    if (s.empty() || s.size() > 32) return false;
    for (char c : s) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

// A whole decimal number within [lo, hi], nothing after it.
bool number(const std::string& s, double lo, double hi, double& out) {
    if (s.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (errno != 0 || *end != '\0' || !std::isfinite(v) || v < lo || v > hi) return false;
    out = v;
    return true;
}

bool set_value(Link& l, const std::string& word) {
    const size_t eq = word.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = word.substr(0, eq), val = word.substr(eq + 1);
    double v = 0;
    if (key == "loss" && number(val, 0, 1, v)) { l.loss = v; return true; }
    if (key == "delay" && number(val, 0, 60000, v)) {
        l.delay_us = static_cast<uint64_t>(std::llround(v * 1000));
        return true;
    }
    if (key == "rssi" && number(val, -200, 20, v)) {
        l.rssi_cdbm = static_cast<int16_t>(std::lround(v * 100));
        return true;
    }
    if (key == "snr" && number(val, -40, 40, v)) {
        l.snr_cdb = static_cast<int16_t>(std::lround(v * 100));
        return true;
    }
    return false;
}

}  // namespace

int Layout::index(const std::string& name) const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i] == name) return static_cast<int>(i);
    return -1;
}

// First words of the lines that tools/run_mesh.py reads from the same file (its WORDS).
const char* const kRunnerWords[] = {"until", "run", "args", "input", "expect"};
static bool runner_word(const std::string& w) {
    return std::find(std::begin(kRunnerWords), std::end(kRunnerWords), w) != std::end(kRunnerWords);
}

bool parse_layout(std::istream& in, Layout& out, std::string& err) {
    struct LinkLine { int line; int a; int b; bool one_way; Link link; };
    Layout lay;
    std::vector<LinkLine> link_lines;
    std::string text;
    int line_no = 0;
    auto fail = [&](const std::string& what) {
        err = "line " + std::to_string(line_no) + ": " + what;
        return false;
    };

    while (std::getline(in, text)) {
        ++line_no;
        const size_t hash = text.find('#');
        if (hash != std::string::npos) text.erase(hash);
        std::istringstream words(text);
        std::vector<std::string> w;
        for (std::string s; words >> s;) w.push_back(s);
        if (w.empty()) continue;
        if (runner_word(w[0])) continue;  // read by the runner, strictly, not here

        if (w[0] == "seed") {
            double v = 0;
            if (w.size() != 2 || !number(w[1], 0, 9007199254740992.0, v) || v != std::floor(v))
                return fail("seed wants one whole number");
            lay.seed = static_cast<uint64_t>(v);
        } else if (w[0] == "node") {
            double start_ms = 0;
            const bool cable = w.size() == 3 && w[2] == "cable";
            if (w.size() < 2 || w.size() > 3 || !valid_name(w[1]) || (w.size() == 3 && !cable &&
                (w[2].compare(0, 6, "start=") != 0 || !number(w[2].substr(6), 0, 86400000, start_ms))))
                return fail("node wants one name of letters, digits, '_' or '-', then start=<ms>, cable or nothing");
            if (lay.index(w[1]) >= 0) return fail("node " + w[1] + " is named twice");
            lay.nodes.push_back(w[1]);
            lay.start_us.push_back(static_cast<uint64_t>(std::llround(start_ms * 1000)));
            lay.cable_line.push_back(cable ? line_no : 0);
        } else if (w[0] == "link") {
            LinkLine ll{line_no, -1, -1, false, Link{}};
            size_t i = 1;
            if (w.size() < 3) return fail("link wants two node names");
            const std::string a = w[i++];
            if (w[i] == ">") { ll.one_way = true; ++i; }
            if (i >= w.size()) return fail("link wants two node names");
            const std::string b = w[i++];
            ll.a = lay.index(a);
            ll.b = lay.index(b);
            if (ll.a < 0) return fail("link names the unknown node " + a);
            if (ll.b < 0) return fail("link names the unknown node " + b);
            if (ll.a == ll.b) return fail("link from a node to itself");
            ll.link.heard = true;
            for (; i < w.size(); ++i)
                if (!set_value(ll.link, w[i])) return fail("cannot read '" + w[i] + "'");
            link_lines.push_back(ll);
        } else {
            return fail("unknown word '" + w[0] + "'");
        }
    }

    if (in.bad()) { err = "cannot read the file"; return false; }
    if (lay.nodes.empty()) { err = "no node line"; return false; }
    const size_t n = lay.nodes.size();
    lay.links.assign(n * n, Link{});
    for (const LinkLine& ll : link_lines) {
        line_no = ll.line;
        for (int dir = 0; dir < (ll.one_way ? 1 : 2); ++dir) {
            const int from = dir == 0 ? ll.a : ll.b, to = dir == 0 ? ll.b : ll.a;
            Link& slot = lay.links[from * n + to];
            if (slot.heard)
                return fail("link " + lay.nodes[from] + " > " + lay.nodes[to] + " is given twice");
            slot = ll.link;
        }
    }
    out = lay;
    return true;
}

bool load_layout(const std::string& path, Layout& out, std::string& err) {
    std::ifstream in(path);
    if (!in) { err = "cannot open " + path; return false; }
    return parse_layout(in, out, err);
}

}  // namespace air
