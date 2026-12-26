#include "GameLibrary.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>

namespace save
{
    namespace
    {
        std::string gDrivePrefix;

        std::string FullPath(const std::string& absPath)
        {
            if (absPath.find(':') != std::string::npos)
                return absPath;
            return gDrivePrefix + absPath;
        }

        bool DirExists(const std::string& path)
        {
            struct stat st{};
            return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
        }

        bool FileExists(const std::string& path, uint32_t* outSize = nullptr)
        {
            struct stat st{};
            if (stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode))
            {
                if (outSize) *outSize = static_cast<uint32_t>(st.st_size);
                return true;
            }
            return false;
        }

        bool EnsureDir(const std::string& path)
        {
            if (DirExists(path)) return true;
            return mkdir(path.c_str(), 0777) == 0 || DirExists(path);
        }

        std::string StripDrivePrefix(const std::string& p)
        {
            auto pos = p.find(':');
            if (pos != std::string::npos && pos + 1 < p.size())
                return p.substr(pos + 1);
            return p;
        }

        std::string ToLower(const std::string& s)
        {
            std::string out = s;
            for (char& c : out)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return out;
        }

        std::string ExtractJsonString(const std::string& json, const char* key)
        {
            std::string needle = std::string("\"") + key + "\"";
            auto kpos = json.find(needle);
            if (kpos == std::string::npos) return "";
            auto colon = json.find(':', kpos + needle.size());
            if (colon == std::string::npos) return "";
            auto q1 = json.find('"', colon + 1);
            if (q1 == std::string::npos) return "";
            auto q2 = json.find('"', q1 + 1);
            if (q2 == std::string::npos) return "";
            return json.substr(q1 + 1, q2 - q1 - 1);
        }

        std::string SanitizeStem(const std::string& name)
        {
            std::string out;
            out.reserve(name.size());
            for (unsigned char c : name)
            {
                if (std::isalnum(c) || c == '-' || c == '_' || c == ' ')
                    out.push_back(static_cast<char>(c));
                else
                    out.push_back('_');
            }
            while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
                out.pop_back();
            if (out.empty()) out = "Game";
            if (out.size() > 48) out.resize(48);
            return out;
        }

        bool EndsWithCI(const std::string& str, const char* suffix)
        {
            size_t slen = std::strlen(suffix);
            if (str.size() < slen) return false;
            return strcasecmp(str.c_str() + str.size() - slen, suffix) == 0;
        }

        bool CopyFileExact(const std::string& src, const std::string& dst)
        {
            FILE* in = std::fopen(src.c_str(), "rb");
            if (!in) return false;
            FILE* out = std::fopen(dst.c_str(), "wb");
            if (!out)
            {
                std::fclose(in);
                return false;
            }
            uint8_t buf[16384];
            size_t totalRead = 0;
            size_t totalWritten = 0;
            while (true)
            {
                size_t n = std::fread(buf, 1, sizeof(buf), in);
                if (n == 0) break;
                totalRead += n;
                size_t w = std::fwrite(buf, 1, n, out);
                totalWritten += w;
                if (w != n) break;
            }
            std::fflush(out);
            std::fclose(in);
            std::fclose(out);
            return totalRead > 0 && totalRead == totalWritten;
        }

        void DetectMkdsFromSaveMagic(GameEntry& entry)
        {
            if (entry.hasMkdsEditor || !entry.hasSave) return;
            FILE* f = std::fopen(entry.savPath.c_str(), "rb");
            if (!f) return;
            uint8_t magic[8] = {};
            if (std::fread(magic, 1, 8, f) == 8)
            {
                if (std::memcmp(magic, "MKDSSV10", 8) == 0)
                {
                    entry.hasMkdsEditor = true;
                    if (entry.gameCode[0] == '\0')
                        std::memcpy(entry.gameCode, "MKDS", 5);
                }
            }
            std::fclose(f);
        }

        void ParseNdsBanner(GameEntry& entry)
        {
            if (!entry.hasRom || entry.romPath.empty()) return;
            FILE* f = std::fopen(entry.romPath.c_str(), "rb");
            if (!f) return;

            uint8_t hdr[0x70];
            if (std::fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr))
            {
                std::fclose(f);
                return;
            }

            std::memcpy(entry.gameCode, hdr + 0x0C, 4);
            entry.gameCode[4] = '\0';

            // Mario Kart DS: AMCE (US), AMCP (EU), AMCJ (JP), AMCK (KR)
            entry.hasMkdsEditor = (std::strncmp(entry.gameCode, "AMC", 3) == 0);

            uint32_t bannerOff = static_cast<uint32_t>(hdr[0x68]) |
                                 (static_cast<uint32_t>(hdr[0x69]) << 8) |
                                 (static_cast<uint32_t>(hdr[0x6A]) << 16) |
                                 (static_cast<uint32_t>(hdr[0x6B]) << 24);
            if (bannerOff > 0 && std::fseek(f, static_cast<long>(bannerOff), SEEK_SET) == 0)
            {
                uint8_t ban[0x440];
                if (std::fread(ban, 1, sizeof(ban), f) == sizeof(ban))
                {
                    std::memcpy(entry.iconTiles, ban + 0x20, 512);
                    for (int i = 0; i < 16; ++i)
                    {
                        entry.iconPal[i] = static_cast<uint16_t>(ban[0x220 + i * 2] | (ban[0x220 + i * 2 + 1] << 8));
                    }
                    entry.hasIcon = true;

                    std::string line1, line2;
                    int lineIdx = 0;
                    for (int i = 0; i < 128; ++i)
                    {
                        uint16_t ch = static_cast<uint16_t>(ban[0x340 + i * 2] | (ban[0x340 + i * 2 + 1] << 8));
                        if (ch == 0) break;
                        if (ch == '\n')
                        {
                            lineIdx++;
                            continue;
                        }
                        char ascii = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : ' ';
                        if (ch == 0x00E9) ascii = 'e';
                        if (ch == 0x00C9) ascii = 'E';
                        if (ch == 0x00E1 || ch == 0x00E3 || ch == 0x00E2) ascii = 'a';
                        if (ch == 0x00F3 || ch == 0x00F5 || ch == 0x00F4) ascii = 'o';
                        if (ch == 0x00ED) ascii = 'i';
                        if (ch == 0x00FA) ascii = 'u';
                        if (ch == 0x00E7) ascii = 'c';
                        if (lineIdx == 0) line1.push_back(ascii);
                        else if (lineIdx == 1) line2.push_back(ascii);
                    }
                    if (!line1.empty()) entry.title = line1;
                    if (!line2.empty()) entry.subtitle = line2;
                }
            }
            std::fclose(f);
        }

        std::string FormatBackupLabel(const std::string& fname, bool& outAuto)
        {
            outAuto = false;
            std::string s = fname;
            if (EndsWithCI(s, ".sav"))
                s.resize(s.size() - 4);
            if (s.rfind("auto_", 0) == 0)
            {
                outAuto = true;
                s = s.substr(5);
            }
            if (s.size() >= 15 && s[8] == '_')
            {
                return s.substr(0, 4) + "-" + s.substr(4, 2) + "-" + s.substr(6, 2) + " " +
                       s.substr(9, 2) + ":" + s.substr(11, 2) + ":" + s.substr(13, 2);
            }
            return s;
        }
    }

    void GameLibrary::InitDrivePrefix()
    {
        if (DirExists("fat:/_pico") || FileExists("fat:/_picoboot.nds") || DirExists("fat:/roms"))
        {
            gDrivePrefix = "fat:";
            chdir("fat:/");
        }
        else if (DirExists("sd:/_pico") || DirExists("sd:/roms"))
        {
            gDrivePrefix = "sd:";
            chdir("sd:/");
        }
        else
        {
            gDrivePrefix = "";
        }
    }

    const std::string& GameLibrary::GetDrivePrefix()
    {
        return gDrivePrefix;
    }

    AppConfig GameLibrary::LoadPicoConfig()
    {
        AppConfig cfg;
        std::vector<uint8_t> raw;
        if (ReadFileAll(FullPath("/_pico/settings.json"), raw))
        {
            std::string json(reinterpret_cast<const char*>(raw.data()), raw.size());
            std::string theme = ExtractJsonString(json, "theme");
            if (!theme.empty())
            {
                if (strcasecmp(theme.c_str(), "ds_light") == 0 || strcasecmp(theme.c_str(), "material") == 0)
                    cfg.darkTheme = false;
                else
                    cfg.darkTheme = true;
            }
            std::string defFolder = StripDrivePrefix(ExtractJsonString(json, "defaultFolder"));
            if (!defFolder.empty() && DirExists(FullPath(defFolder)))
            {
                cfg.gamesFolder = defFolder;
            }
        }
        return cfg;
    }

    std::vector<GameEntry> GameLibrary::ScanGames(const std::string& preferredFolder, bool savesOnly)
    {
        std::string folder;
        const char* candidates[] = {
            preferredFolder.c_str(),
            "/roms/nds",
            "/roms",
            "/nds",
            "/ds",
            "/games",
            "/jogos",
            "/"
        };
        for (const char* c : candidates)
        {
            if (c && c[0] != '\0' && DirExists(FullPath(c)))
            {
                folder = FullPath(c);
                break;
            }
        }
        if (folder.empty()) folder = FullPath("/");
        if (folder.size() > gDrivePrefix.size() + 1 && folder.back() == '/') folder.pop_back();

        std::vector<GameEntry> list;
        DIR* dir = opendir(folder.c_str());
        if (!dir) return list;

        bool isRoot = (!folder.empty() && folder.back() == '/');
        auto joinPath = [&](const std::string& fname) {
            return isRoot ? (folder + fname) : (folder + "/" + fname);
        };

        // Single directory pass: collect .nds and .sav filenames in memory (zero per-file stat() yet!)
        std::unordered_map<std::string, std::string> romByStemLower;
        std::unordered_map<std::string, std::string> savByStemLower;
        std::vector<std::string> savStems;
        std::vector<std::string> romStems;

        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr)
        {
            const char* name = ent->d_name;
            if (!name || name[0] == '.') continue;
            std::string fname(name);
            if (EndsWithCI(fname, ".sav"))
            {
                std::string stem = fname.substr(0, fname.size() - 4);
                std::string key = ToLower(stem);
                if (savByStemLower.find(key) == savByStemLower.end())
                {
                    savByStemLower[key] = fname;
                    savStems.push_back(stem);
                }
            }
            else if (EndsWithCI(fname, ".nds"))
            {
                if (strcasecmp(name, "_picoboot.nds") == 0 || strcasecmp(name, "BOOT.NDS") == 0) continue;
                std::string stem = fname.substr(0, fname.size() - 4);
                std::string key = ToLower(stem);
                if (romByStemLower.find(key) == romByStemLower.end())
                {
                    romByStemLower[key] = fname;
                    romStems.push_back(stem);
                }
            }
        }
        closedir(dir);

        if (savesOnly)
        {
            // FAST PATH: Only build entries for games that actually have a .sav file!
            list.reserve(savStems.size());
            for (const std::string& stem : savStems)
            {
                std::string key = ToLower(stem);
                GameEntry g;
                g.safeStem = SanitizeStem(stem);
                g.title = stem;
                g.fileName = savByStemLower[key];
                g.savPath = joinPath(g.fileName);

                uint32_t sz = 0;
                g.hasSave = FileExists(g.savPath, &sz);
                g.saveSize = sz;

                auto romIt = romByStemLower.find(key);
                if (romIt != romByStemLower.end())
                {
                    g.hasRom = true;
                    g.romPath = joinPath(romIt->second);
                    ParseNdsBanner(g);
                }
                if (!g.hasMkdsEditor)
                {
                    DetectMkdsFromSaveMagic(g);
                }
                g.backupCount = -1; // Lazy-loaded on selection for instant boot!
                list.push_back(std::move(g));
            }
        }
        else
        {
            list.reserve(romStems.size());
            for (const std::string& stem : romStems)
            {
                std::string key = ToLower(stem);
                GameEntry g;
                g.safeStem = SanitizeStem(stem);
                g.title = stem;
                g.fileName = romByStemLower[key];
                g.hasRom = true;
                g.romPath = joinPath(g.fileName);

                auto savIt = savByStemLower.find(key);
                if (savIt != savByStemLower.end())
                {
                    g.savPath = joinPath(savIt->second);
                    uint32_t sz = 0;
                    g.hasSave = FileExists(g.savPath, &sz);
                    g.saveSize = sz;
                }
                else
                {
                    g.savPath = joinPath(stem + ".sav");
                    g.hasSave = false;
                    g.saveSize = 0;
                }

                ParseNdsBanner(g);
                g.backupCount = -1;
                list.push_back(std::move(g));
            }
        }

        std::sort(list.begin(), list.end(), [](const GameEntry& a, const GameEntry& b) {
            return strcasecmp(a.title.c_str(), b.title.c_str()) < 0;
        });
        return list;
    }

    void GameLibrary::EnsureBackupCountLoaded(GameEntry& game)
    {
        if (game.backupCount < 0)
        {
            game.backupCount = static_cast<int>(ListBackups(game).size());
        }
    }

    void GameLibrary::RefreshGameSaveState(GameEntry& game)
    {
        uint32_t sz = 0;
        game.hasSave = FileExists(game.savPath, &sz);
        game.saveSize = game.hasSave ? sz : 0;
        game.backupCount = static_cast<int>(ListBackups(game).size());
    }

    std::string GameLibrary::GetBackupDir(const GameEntry& game)
    {
        return FullPath("/_pico/backups/" + game.safeStem);
    }

    std::vector<BackupEntry> GameLibrary::ListBackups(const GameEntry& game)
    {
        std::vector<BackupEntry> out;
        std::string dirPath = GetBackupDir(game);
        DIR* dir = opendir(dirPath.c_str());
        if (!dir) return out;

        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr)
        {
            const char* name = ent->d_name;
            if (!name || name[0] == '.') continue;
            std::string fname(name);
            if (!EndsWithCI(fname, ".sav")) continue;
            std::string full = dirPath + "/" + fname;
            uint32_t sz = 0;
            if (!FileExists(full, &sz)) continue;

            BackupEntry b;
            b.filePath = full;
            b.fileName = fname;
            b.size = sz;
            b.displayTime = FormatBackupLabel(fname, b.isAuto);
            out.push_back(std::move(b));
        }
        closedir(dir);

        std::sort(out.begin(), out.end(), [](const BackupEntry& a, const BackupEntry& b) {
            return a.displayTime > b.displayTime;
        });
        return out;
    }

    bool GameLibrary::CreateBackup(const GameEntry& game, bool isAuto, std::string& outName)
    {
        if (!FileExists(game.savPath)) return false;
        if (!EnsureDir(FullPath("/_pico")) || !EnsureDir(FullPath("/_pico/backups")) || !EnsureDir(GetBackupDir(game)))
            return false;

        time_t now = time(nullptr);
        struct tm* t = localtime(&now);
        char stamp[32];
        if (t)
        {
            std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d_%02d%02d%02d",
                          t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                          t->tm_hour, t->tm_min, t->tm_sec);
        }
        else
        {
            std::snprintf(stamp, sizeof(stamp), "00000000_000000");
        }

        std::string base = (isAuto ? "auto_" : "") + std::string(stamp);
        std::string fname = base + ".sav";
        std::string full = GetBackupDir(game) + "/" + fname;
        int suffix = 1;
        while (FileExists(full) && suffix < 99)
        {
            char extra[8];
            std::snprintf(extra, sizeof(extra), "_%02d", suffix++);
            fname = base + extra + ".sav";
            full = GetBackupDir(game) + "/" + fname;
        }

        if (!CopyFileExact(game.savPath, full))
            return false;

        outName = fname;
        return true;
    }

    bool GameLibrary::RestoreBackup(const GameEntry& game, const BackupEntry& backup, std::string& outError)
    {
        if (!FileExists(backup.filePath))
        {
            outError = "Backup file missing";
            return false;
        }
        if (FileExists(game.savPath))
        {
            std::string dummy;
            CreateBackup(game, true, dummy);
        }
        if (!CopyFileExact(backup.filePath, game.savPath))
        {
            outError = "Write failed";
            return false;
        }
        return true;
    }

    bool GameLibrary::DeleteBackup(const BackupEntry& backup)
    {
        return unlink(backup.filePath.c_str()) == 0;
    }

    bool GameLibrary::DeleteSave(const GameEntry& game)
    {
        if (game.savPath.empty()) return false;
        return unlink(game.savPath.c_str()) == 0;
    }

    bool GameLibrary::ReadFileAll(const std::string& path, std::vector<uint8_t>& outBuf)
    {
        uint32_t sz = 0;
        if (!FileExists(path, &sz) || sz == 0) return false;
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        outBuf.resize(sz);
        size_t n = std::fread(outBuf.data(), 1, sz, f);
        std::fclose(f);
        return n == sz;
    }

    bool GameLibrary::WriteFileSafe(const std::string& path, const uint8_t* data, size_t size)
    {
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return false;
        size_t w = std::fwrite(data, 1, size, f);
        std::fflush(f);
        std::fclose(f);
        return w == size;
    }

    std::string GameLibrary::FormatSize(uint32_t bytes)
    {
        char buf[32];
        if (bytes == 0) return "No Save";
        if (bytes >= 1024 * 1024)
            std::snprintf(buf, sizeof(buf), "%.1f MB", bytes / (1024.0 * 1024.0));
        else if (bytes >= 1024)
            std::snprintf(buf, sizeof(buf), "%lu KB", static_cast<unsigned long>(bytes / 1024u));
        else
            std::snprintf(buf, sizeof(buf), "%lu B", static_cast<unsigned long>(bytes));
        return buf;
    }
}
