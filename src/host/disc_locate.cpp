#include "host/disc_locate.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace spe::host {

namespace fs = std::filesystem;

namespace {

bool is_file(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(p, ec);
}

bool has_chd_extension(const fs::path& p) {
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".chd";
}

DiscChoice explicit_path(DiscChoice c, const fs::path& path, const char* rule) {
    c.path = path;
    c.rule = rule;
    c.tried.push_back(path);
    c.found = is_file(path);
    if (!c.found) c.note = std::string(rule) + " names " + path.string() + ", which is not a file";
    return c;
}

}  // namespace

DiscChoice locate_play_disc(const std::string& flag, const std::string& env, const std::string& setting,
                            const fs::path& settings_dir, const fs::path& exe_dir, const fs::path& cwd) {
    DiscChoice c;
    if (!flag.empty()) return explicit_path(c, flag, "--disc");
    if (!env.empty()) return explicit_path(c, env, "SPE_DISC");
    if (!setting.empty()) {
        fs::path p(setting);
        if (p.is_relative()) p = settings_dir / p;
        return explicit_path(c, p.lexically_normal(), "settings");
    }

    // Beside the exe: the image's own name first (when the port sets one), else the only CHD there.
    const bool has_name = *kDiscFileName != 0;
    if (has_name) {
        const fs::path named = exe_dir / kDiscFileName;
        c.tried.push_back(named);
        if (is_file(named)) {
            c.found = true, c.path = named, c.rule = "beside the exe";
            return c;
        }
    }
    std::vector<fs::path> chds;
    std::error_code ec;
    for (fs::directory_iterator it(exe_dir, ec), end; !ec && it != end; it.increment(ec))
        if (has_chd_extension(it->path()) && is_file(it->path())) chds.push_back(it->path());
    std::sort(chds.begin(), chds.end());
    c.tried.push_back(exe_dir / "*.chd");
    if (chds.size() == 1) {
        c.found = true, c.path = chds[0], c.rule = "beside the exe";
        return c;
    }
    if (chds.size() > 1) {
        c.note = std::to_string(chds.size()) + " .chd files beside " + kExeName +
                 (has_name ? std::string(" and none named ") + kDiscFileName : std::string()) +
                 "; set disc= to the one to play";
        return c;
    }

    // The dev tree: local/<image> (without a set name: the first .chd in local/) in the current folder, then beside
    // the exe and in each folder above it.
    std::vector<fs::path> dev{cwd};
    for (fs::path dir = exe_dir; !dir.empty() && dir != dir.root_path(); dir = dir.parent_path()) dev.push_back(dir);
    for (const fs::path& d : dev) {
        fs::path p = d / "local" / (has_name ? kDiscFileName : "*.chd");
        if (std::find(c.tried.begin(), c.tried.end(), p) != c.tried.end()) continue;  // the cwd is often the exe's folder
        c.tried.push_back(p);
        if (!has_name) {
            std::vector<fs::path> local;
            for (fs::directory_iterator it(d / "local", ec), end; !ec && it != end; it.increment(ec))
                if (has_chd_extension(it->path()) && is_file(it->path())) local.push_back(it->path());
            ec.clear();
            if (local.empty()) continue;
            std::sort(local.begin(), local.end());
            p = local.front();
        }
        if (is_file(p)) {
            c.found = true, c.path = p, c.rule = "dev tree";
            return c;
        }
    }
    return c;
}

std::string disc_not_found_message(const DiscChoice& choice, const fs::path& settings_path) {
    std::string m = "No disc image found";
    m += choice.note.empty() ? "." : ": " + choice.note + ".";
    m += std::string("\n") + kPortName + " needs your own " + kGameTitle + " disc image as a .chd file. Either put it "
         "beside " + kExeName + ", or set its full path in ";
    m += settings_path.string();
    m += " (section [game], disc = C:\\path\\to\\image.chd).\nLooked at:";
    for (const fs::path& p : choice.tried) m += "\n  " + p.string();
    m += "\n";
    return m;
}

}  // namespace spe::host
