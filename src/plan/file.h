// Files that survive a crash: written beside the old one, checked, then moved over it. The last good ones are kept.
#pragma once
#include <string>
#include <vector>
namespace plan {
bool ReadFile(const std::string& path, std::string* out);
bool SaveSafely(const std::string& path, const std::string& text, std::string* why);
// The newest that is whole: path, then path.1, path.2, path.3. *from says which one it was.
bool LoadSafely(const std::string& path, std::string* text, std::string* from);
// Which file goes with a save of the game: its own, or fresh, that of a new game that was not saved yet? The first save of a new map may be
// the one the game makes while it closes. fresh is older than that save then, but younger than what a deleted save of that name left behind.
bool IsFresh(const std::string& own, const std::string& fresh, const std::string& save);
// The folders of all mods, us first, so that others can replace what is in it: the game's mods folder, what the loader unpacked there from zips
// (we may lie in there ourselves), the player's own, and the Workshop's. theirs: the player's mods folder, "" when it is not known
std::vector<std::string> ModFolders(const std::string& us, const std::string& theirs);
// A mod's data files of one sort: "prices.toml" itself and any "<name>.prices.toml". Named after the mod they do not hide each other from the loader.
std::vector<std::string> FilesOf(const std::string& folder, const std::string& sort);
}
