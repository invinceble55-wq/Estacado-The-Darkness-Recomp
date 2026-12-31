#include "player_paths.h"
#include <fstream>

int main() {
    using namespace native_player;
    LinuxSaveRoot temp(false);
    if (setenv("XDG_DATA_HOME",temp.path().c_str(),1)) return 1;
    auto folder = temp.path() / "A game (disc) $1 ' ;";
    fs::create_directories(folder / "Content");
    fs::create_directories(folder / "System");
    LinuxSaveRoot dev(true);
    LinuxSaveRoot probe(true,true);
    {
        LinuxSaveRoot player(LinuxSaveRoot::Kind::Player);
        if (player.path() != temp.path() / "estacado-native" ||
            player.path() == dev.path() || player.path() == probe.path()) return 2;
        if (!PreviousGame(player).empty() || GameFolder(folder)) return 3;
        std::ofstream(folder / "default.xex") << "test";
        RememberGame(player,folder);
        try { LinuxSaveRoot duplicate(LinuxSaveRoot::Kind::Player); return 4; }
        catch (const std::runtime_error&) {}
        try { RememberGame(player,temp.path()); return 5; }
        catch (const std::invalid_argument&) {}
    }
    LinuxSaveRoot player(LinuxSaveRoot::Kind::Player);
    if (PreviousGame(player) != folder) return 6;
    fs::rename(folder, temp.path() / "Moved");
    if (!PreviousGame(player).empty()) return 7;
    const auto game = temp.path() / "Moved";
    const auto path = player.path() / "game-directory";
    const auto old = player.path() / "unchanged";
    fs::rename(path,old);
    fs::create_symlink(old,path);
    if (!PreviousGame(player).empty()) return 8;
    RememberGame(player,game);
    if (fs::is_symlink(path) || PreviousGame(player)!=game) return 9;
    if (fs::file_size(old)!=folder.native().size()) return 10;
    std::ofstream(path,std::ios::binary) << game.native() << char(0) << "junk";
    if (!PreviousGame(player).empty()) return 11;
    std::ofstream(path) << std::string(4097,'x');
    if (!PreviousGame(player).empty()) return 12;
    fs::rename(game / "Content", game / "CONTENT");
    fs::rename(game / "System", game / "system");
    fs::rename(game / "default.xex", game / "DEFAULT.XEX");
    if (!GameFolder(game) || GameChild(game, "default.xex") != game / "DEFAULT.XEX") return 13;
    std::ofstream(game / "Default.Xex") << "ambiguous";
    if (GameFolder(game)) return 14;
    std::ofstream(game / "default.xex") << "exact";
    return !GameFolder(game) || GameChild(game, "default.xex") != game / "default.xex";
}
