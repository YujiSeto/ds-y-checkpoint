#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace save
{
    struct AppConfig
    {
        bool darkTheme = true;
        std::string gamesFolder = "/roms";
    };

    struct GameEntry
    {
        std::string romPath;
        std::string savPath;
        std::string fileName;
        std::string safeStem;
        std::string title;
        std::string subtitle;
        char gameCode[5] = {0, 0, 0, 0, 0};

        bool hasRom = false;
        bool hasIcon = false;
        uint8_t iconTiles[512] = {};
        uint16_t iconPal[16] = {};

        bool hasSave = false;
        uint32_t saveSize = 0;
        int backupCount = -1; // -1 = lazy (not yet counted)
        bool hasMkdsEditor = false;
    };

    struct BackupEntry
    {
        std::string filePath;
        std::string fileName;
        std::string displayTime;
        uint32_t size = 0;
        bool isAuto = false;
    };

    class GameLibrary
    {
    public:
        static void InitDrivePrefix();
        static const std::string& GetDrivePrefix();
        static AppConfig LoadPicoConfig();

        // Fast single-pass scan. When savesOnly == true, only .sav files (and their matching .nds icons) are loaded.
        static std::vector<GameEntry> ScanGames(const std::string& preferredFolder, bool savesOnly = true);

        // Lazy-loads backup count & fresh save size for a single entry
        static void EnsureBackupCountLoaded(GameEntry& game);
        static void RefreshGameSaveState(GameEntry& game);

        static std::string GetBackupDir(const GameEntry& game);
        static std::vector<BackupEntry> ListBackups(const GameEntry& game);

        static bool CreateBackup(const GameEntry& game, bool isAuto, std::string& outName);
        static bool RestoreBackup(const GameEntry& game, const BackupEntry& backup, std::string& outError);
        static bool DeleteBackup(const BackupEntry& backup);
        static bool DeleteSave(const GameEntry& game);

        static bool ReadFileAll(const std::string& path, std::vector<uint8_t>& outBuf);
        static bool WriteFileSafe(const std::string& path, const uint8_t* data, size_t size);
        static std::string FormatSize(uint32_t bytes);
    };
}
