// Event-aligned input: port fields map to oracle frames by the n-th entry into each scene/mode state.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "app/input_script.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

}  // namespace

int main() {
    const auto path = std::filesystem::temp_directory_path() / "spe_test_scenes.tsv";
    {
        std::ofstream f(path);
        f << "frame\told\tnew\n"
             "941\t0600d214/18\t0600d710/18\n"
             "1150\t0600d710/18\t0600d710/1a\n"
             "1400\t0600d710/1a\t0600d710/0c\n"
             "2000\t0600d710/0c\t0600d710/1a\n";
    }
    spe::app::EventClock clock;
    std::string error;
    check(clock.load(path.string(), error), error.c_str());
    std::filesystem::remove(path);
    check(clock.oracle_frame(10) == 10, "before any shared state the frame is the field");
    clock.port_state("0600d214/18", 28);  // not entered in the oracle log: offset unchanged
    check(clock.oracle_frame(30) == 30, "a state the oracle log lacks keeps the offset");
    clock.port_state("0600d710/18", 51);
    check(clock.oracle_frame(51) == 941 && clock.oracle_frame(60) == 950, "aligned on the first entry");
    clock.port_state("0600d710/1a", 53);
    check(clock.oracle_frame(53) == 1150, "next state realigns");
    clock.port_state("0600d710/0c", 300);
    clock.port_state("0600d710/1a", 900);
    check(clock.oracle_frame(905) == 2005, "second entry aligns with the oracle's second entry");
    clock.port_state("0600d710/1a", 1500);
    check(clock.oracle_frame(1500) == 2600, "a third entry the oracle never made keeps the last offset");

    // Menu handlers from handlers.tsv beside scenes.tsv: the menu scene is entered at 4717 but runs from 4801.
    const auto dir = std::filesystem::temp_directory_path() / "spe_test_align";
    std::filesystem::create_directories(dir);
    {
        std::ofstream f(dir / "scenes.tsv");
        f << "frame\told\tnew\n4717\t06022894/0c\t06022b5c/0c\n";
        std::ofstream h(dir / "handlers.tsv");
        h << "frame\told\tnew\n4801\t00000000\t06022d8a\n4817\t06022d8a\t06022dd8\n";
    }
    spe::app::EventClock menu;
    check(menu.load((dir / "scenes.tsv").string(), error), error.c_str());
    std::filesystem::remove_all(dir);
    menu.port_state("06022b5c/0c", 3427);
    check(menu.oracle_frame(3427) == 4717, "scene event aligns");
    menu.port_state("h:06022d8a", 3428);
    check(menu.oracle_frame(3428) == 4801, "the first handler realigns on the menu's start");
    menu.port_state("h:06022dd8", 3444);
    check(menu.oracle_frame(3450) == 4823, "handler changes realign");
    if (failures == 0) std::printf("ok\n");
    return failures == 0 ? 0 : 1;
}
