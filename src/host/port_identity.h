// The port's names, in one place (docs/NEW_PORT.md, day 0). Messages, the settings file's comments and the disc search
// read them; the exe's own name is set in src/app/CMakeLists.txt.
#pragma once

namespace spe::host {

// The port, as the player sees it (messages, the window title).
inline constexpr const char* kPortName = "Supra";
// The game and release the port is for, as the owner's disc image names it.
inline constexpr const char* kGameTitle = "Sega Touring Car Championship (USA)";
// The image's file name in the dev tree (local/<this>) and beside the exe. Empty: any single .chd is taken.
inline constexpr const char* kDiscFileName = "Sega Touring Car Championship (USA).chd";
// The exe's file name, for messages.
inline constexpr const char* kExeName = "supra.exe";
// The base name of the files beside the exe: <stem>.ini (settings), <stem>.sav (saves). Matches kExeName's stem.
inline constexpr const char* kFileStem = "supra";
// The portable folder inside the release zip and the zip's prefix: "<this>/<exe>", "<this>-1.2.0-win64.zip". Must equal
// FOLDER in scripts/package.py.
inline constexpr const char* kPackageName = "Supra";
// The GitHub repository the update check reads releases from, "owner/repo" (Stratos D0008). The owner named it on
// 2026-12-15; it does not exist yet. Until it has a release GitHub answers 404 (update_net.cpp reports it as a failed
// check); before `play` calls app::UpdateCheck, check that this stays silent for the player, or empty this until then.
inline constexpr const char* kReleaseRepo = "danisandoval/Supra";

}  // namespace spe::host
