#include "host/update_install.h"

#include "host/atomic_file.h"
#include "host/port_identity.h"

namespace fs = std::filesystem;

namespace spe::host::update {

namespace {

fs::path with_suffix(const fs::path& p, const char* suffix) {
    fs::path out = p;
    out += suffix;
    return out;
}

}  // namespace

std::vector<std::string> package_entries() {
    std::vector<std::string> out;
    for (const std::string& f : updated_files()) out.push_back(std::string(kPackageName) + "/" + f);
    return out;
}

bool install(const fs::path& exe, const std::vector<ZipEntry>& entries, std::vector<std::string>& notes,
             std::string& error) {
    const std::vector<std::string> names = updated_files();
    if (entries.size() != names.size() || entries.empty()) return error = "the package's files are not all there", false;
    const std::string& program = entries[0].data;
    if (program.size() < 2 || program[0] != 'M' || program[1] != 'Z') return error = "the new program is not one", false;
    const fs::path fresh = with_suffix(exe, ".new"), old = with_suffix(exe, ".old");
    std::error_code ec;
    if (!write_file_atomic(fresh, program, error)) return error = "the folder cannot be written: " + error, false;
    fs::remove(old, ec);  // (an older update's; still locked, the rename below says so)
    fs::rename(exe, old, ec);
    if (ec) {
        error = "the program could not be moved aside: " + ec.message();
        fs::remove(fresh, ec);
        return false;
    }
    fs::rename(fresh, exe, ec);
    if (ec) {
        error = "the new program could not be put in place: " + ec.message();
        std::error_code back;
        fs::rename(old, exe, back);
        fs::remove(fresh, back);
        return false;
    }
    const fs::path dir = exe.parent_path();
    for (std::size_t k = 1; k < names.size(); ++k) {
        std::string why;
        if (!write_file_atomic(dir / names[k], entries[k].data, why)) notes.push_back(names[k] + " not updated: " + why);
    }
    return true;
}

bool remove_old_program(const fs::path& exe) {
    const fs::path old = with_suffix(exe, ".old");
    std::error_code ec;
    if (!fs::exists(old, ec)) return true;
    return fs::remove(old, ec) && !ec;
}

}  // namespace spe::host::update
