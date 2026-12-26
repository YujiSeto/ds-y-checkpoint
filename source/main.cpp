#include <nds.h>
#include <fat.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "ui/Theme.h"
#include "ui/Sprites.h"
#include "ui/Canvas.h"
#include "save/GameLibrary.h"
#include "editors/MkdsSave.h"
#include "editors/ValueSearch.h"

using namespace ui;
using namespace save;
using namespace editors;

namespace
{
    alignas(32) uint16_t gTopBackBuf[kScreenW * kScreenH];
    alignas(32) uint16_t gBotBackBuf[kScreenW * kScreenH];

    int gTopBgId = 0;
    int gBotBgId = 0;

    constexpr int kGridCols = 4;
    constexpr int kGridRows = 3;
    constexpr int kGridPerPage = kGridCols * kGridRows; // 12 icons on screen at once

    enum class Screen
    {
        Games,
        GameHub,
        Backups,
        MkdsEditor,
        ValueEditor,
    };

    enum class ConfirmAction
    {
        None,
        RestoreBackup,
        DeleteBackup,
        DeleteActiveSave,
    };

    struct Rect
    {
        int x, y, w, h;
        bool Contains(int px, int py) const
        {
            return px >= x && px < x + w && py >= y && py < y + h;
        }
    };

    struct AppState
    {
        bool darkTheme = true;
        bool savesOnly = true;
        bool running = true;
        bool fatOk = false;
        bool menuOpen = false;
        int menuSel = 0;

        std::string gamesFolder = "/roms";
        std::string userName = "DS Y Checkpoint";

        Screen screen = Screen::Games;
        std::vector<GameEntry> games;
        int gameSel = 0;
        int gameScrollRow = 0;

        int hubSel = 0;

        std::vector<BackupEntry> backups;
        int backupSel = 0;
        int backupScroll = 0;

        ConfirmAction confirm = ConfirmAction::None;
        int confirmSel = 0;

        // MKDS Editor state
        std::vector<uint8_t> rawSaveBuf;
        mkds::MkdsSave mkdsSave;
        int mkdsSel = 0;
        int mkdsScroll = 0;

        // Generic Value Editor state
        bool val32Bit = false;
        uint32_t searchVal = 100;
        uint32_t editVal = 999;
        std::vector<ValueMatch> valMatches;
        int valMatchSel = 0;
        bool valPickingOffset = false;

        // Toast notification
        std::string toastText;
        uint16_t toastColor = 0;
        int toastTimer = 0;
    };

    const ThemePalette& ActiveTheme(const AppState& app)
    {
        return app.darkTheme ? kDarkTheme : kLightTheme;
    }

    void ShowToast(AppState& app, const std::string& msg, uint16_t color)
    {
        app.toastText = msg;
        app.toastColor = color;
        app.toastTimer = 140;
    }

    void FlushScreens()
    {
        DC_FlushRange(gTopBackBuf, sizeof(gTopBackBuf));
        DC_FlushRange(gBotBackBuf, sizeof(gBotBackBuf));
        swiWaitForVBlank();
        dmaCopyHalfWords(3, gTopBackBuf, bgGetGfxPtr(gTopBgId), sizeof(gTopBackBuf));
        dmaCopyHalfWords(3, gBotBackBuf, bgGetGfxPtr(gBotBgId), sizeof(gBotBackBuf));
    }

    void DrawLoadingSplash(Canvas& topC, Canvas& botC, bool dark, const char* msg)
    {
        const auto& t = dark ? kDarkTheme : kLightTheme;
        topC.Clear(t.bg);
        botC.Clear(t.bg);

        topC.DrawRoundedRect(36, 56, 184, 80, 10, t.card, t.cardBorder);
        topC.BlitSprite16(120, 68, SpriteId::Checkpoint, t);
        topC.DrawTextCentered(128, 92, "DS Y Checkpoint", t.text, 1);
        topC.DrawTextCentered(128, 108, msg, t.textMuted, 1);

        botC.DrawTextCentered(128, 92, "Loading...", t.textSubtle, 1);
        FlushScreens();
    }

    std::string ReadConsoleUserName()
    {
        std::string out;
        int len = PersonalData->nameLen;
        if (len > 10) len = 10;
        for (int i = 0; i < len; ++i)
        {
            uint16_t ch = PersonalData->name[i];
            if (ch == 0) break;
            if (ch >= 0x20 && ch <= 0x7E)
                out.push_back(static_cast<char>(ch));
        }
        return out.empty() ? "DS Y Checkpoint" : out;
    }

    void ReadBatteryStatus(int& outBars, bool& outCharging)
    {
        uint32_t lvl = getBatteryLevel();
        outCharging = (lvl & BIT(7)) != 0;
        uint32_t raw = lvl & 0x0Fu;
        if (isDSiMode())
        {
            if (raw >= 15)      outBars = 4;
            else if (raw >= 11) outBars = 3;
            else if (raw >= 7)  outBars = 2;
            else                outBars = 1;
        }
        else
        {
            outBars = (raw > 1) ? 4 : 1;
        }
    }

    void EnsureSelectedLoaded(AppState& app)
    {
        if (!app.games.empty() && app.gameSel >= 0 && app.gameSel < static_cast<int>(app.games.size()))
        {
            GameLibrary::EnsureBackupCountLoaded(app.games[app.gameSel]);
        }
    }

    void SyncGridScroll(AppState& app)
    {
        int row = app.gameSel / kGridCols;
        if (row < app.gameScrollRow) app.gameScrollRow = row;
        if (row >= app.gameScrollRow + kGridRows) app.gameScrollRow = row - (kGridRows - 1);
        if (app.gameScrollRow < 0) app.gameScrollRow = 0;
    }

    void RescanLibrary(AppState& app, Canvas& topC, Canvas& botC)
    {
        DrawLoadingSplash(topC, botC, app.darkTheme,
                          app.savesOnly ? "Scanning saves..." : "Scanning all ROMs...");
        app.games = GameLibrary::ScanGames(app.gamesFolder, app.savesOnly);
        app.gameSel = 0;
        app.gameScrollRow = 0;
        EnsureSelectedLoaded(app);
    }

    // -------------------------------------------------------------------------
    // Top Screen Rendering
    // -------------------------------------------------------------------------
    void DrawTopStatusBar(Canvas& c, const AppState& app, const ThemePalette& t)
    {
        c.FillRect(0, 0, kScreenW, 18, t.statusBar);
        c.DrawHLine(0, 18, kScreenW, t.cardBorder);

        c.BlitSprite16(4, 1, SpriteId::Checkpoint, t);
        c.DrawTextClipped(23, 5, 130, "DS Y Checkpoint", t.text, 1);

        time_t now = time(nullptr);
        struct tm* lt = localtime(&now);
        char clockBuf[16];
        if (lt)
            std::snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", lt->tm_hour, lt->tm_min);
        else
            std::snprintf(clockBuf, sizeof(clockBuf), "--:--");
        c.DrawTextRight(231, 5, clockBuf, t.textMuted, 1);

        int bars = 4;
        bool charging = false;
        ReadBatteryStatus(bars, charging);
        c.DrawBattery(235, 5, bars, charging, t);
    }

    void DrawTopScreen(Canvas& c, const AppState& app)
    {
        const auto& t = ActiveTheme(app);
        c.Clear(t.bg);
        DrawTopStatusBar(c, app, t);

        if (!app.fatOk)
        {
            c.DrawRoundedRect(14, 48, 228, 92, 8, t.card, t.rose);
            c.DrawTextCentered(128, 66, "SD Card Not Ready", t.rose, 1);
            c.DrawTextCentered(128, 86, "Could not mount FAT filesystem.", t.textMuted, 1);
            c.DrawTextCentered(128, 102, "Boot from DS Y Launcher (DSpico).", t.textSubtle, 1);
            c.DrawTextCentered(128, 122, "Press START to open Menu.", t.text, 1);
            return;
        }

        if (app.games.empty())
        {
            c.DrawRoundedRect(14, 42, 228, 108, 8, t.card, t.cardBorder);
            c.BlitSprite16(120, 54, SpriteId::Checkpoint, t);
            c.DrawTextCentered(128, 78, app.savesOnly ? "No .sav Files Found" : "No .nds ROMs Found", t.text, 1);
            c.DrawTextCentered(128, 94, ("Folder: " + app.gamesFolder).c_str(), t.textMuted, 1);
            c.DrawTextCentered(128, 112, "Play a game once to create a .sav", t.textSubtle, 1);
            c.DrawTextCentered(128, 128, "Press START for Menu / Exit", t.textMuted, 1);
            return;
        }

        const GameEntry& g = app.games[app.gameSel];

        if (app.screen == Screen::MkdsEditor)
        {
            auto st = app.mkdsSave.GetStats();

            c.DrawRoundedRect(10, 26, 236, 56, 8, t.card, t.gold);
            c.DrawRoundedRect(18, 34, 40, 40, 6, t.statusBar, t.cardBorder);
            if (st.hasEmblem)
                c.BlitMkdsEmblem32(22, 38, app.mkdsSave.GetEmblemData());
            else if (g.hasIcon)
                c.BlitNdsIcon32(22, 38, g.iconTiles, g.iconPal);

            c.DrawTextClipped(66, 36, 172, "Mario Kart DS Editor", t.gold, 1);
            std::string racerLine = "Racer: " + st.nickname + "  [" + g.gameCode + "]";
            c.DrawTextClipped(66, 50, 172, racerLine.c_str(), t.text, 1);
            c.DrawTextClipped(66, 64, 172,
                app.mkdsSave.IsDirty() ? "Unsaved changes - Press Y to Save" : "All sections CRC-16 verified",
                app.mkdsSave.IsDirty() ? t.gold : t.emerald, 1);

            char b1[32], b2[32], b3[32], b4[32];
            std::snprintf(b1, sizeof(b1), "%d / 12", st.unlockedChars);
            std::snprintf(b2, sizeof(b2), st.kartTier >= 3 ? "All 36" : "Tier %d/3", st.kartTier);
            std::snprintf(b3, sizeof(b3), "%d/32 (3*:%d)", st.goldCups, st.threeStarCups);
            std::snprintf(b4, sizeof(b4), "%d / 63", st.beatenMissions);

            auto drawStatCard = [&](int x, int y, SpriteId spr, const char* label, const char* val, bool complete) {
                c.DrawRoundedRect(x, y, 114, 38, 7, t.card, complete ? t.emerald : t.cardBorder);
                c.BlitSprite16(x + 7, y + 11, spr, t);
                c.DrawText(x + 28, y + 8, label, t.textMuted, 1);
                c.DrawText(x + 28, y + 21, val, complete ? t.emerald : t.text, 1);
            };

            drawStatCard(10,  89, SpriteId::Driver, "Drivers",  b1, st.unlockedChars == 12);
            drawStatCard(132, 89, SpriteId::Kart,   "Karts",    b2, st.kartTier >= 3);
            drawStatCard(10, 133, SpriteId::Trophy, "GP Gold",  b3, st.goldCups == 32 && st.threeStarCups == 32);
            drawStatCard(132,133, SpriteId::Flag,   "Missions", b4, st.beatenMissions == 63);

            c.DrawTextCentered(128, 178, "Auto-backup created before saving", t.textSubtle, 1);
        }
        else
        {
            // Highlighted Game Hero Card
            c.DrawRoundedRect(10, 26, 236, 72, 8, t.card, g.hasMkdsEditor ? t.gold : t.cardBorder);
            c.DrawRoundedRect(18, 37, 44, 44, 7, t.statusBar, t.cardBorder);
            if (g.hasIcon)
                c.BlitNdsIcon32(24, 43, g.iconTiles, g.iconPal);
            else
                c.BlitSprite16(32, 51, SpriteId::Checkpoint, t);

            c.DrawTextClipped(70, 36, 168, g.title.c_str(), t.text, 1);
            if (!g.subtitle.empty())
                c.DrawTextClipped(70, 49, 168, g.subtitle.c_str(), t.textMuted, 1);
            else
                c.DrawTextClipped(70, 49, 168, g.fileName.c_str(), t.textMuted, 1);

            c.DrawRoundedFill(70, 67, 38, 16, 4, t.pill);
            c.DrawTextCentered(89, 71, g.gameCode[0] ? g.gameCode : "SAV", t.textMuted, 1);

            std::string savStr = GameLibrary::FormatSize(g.saveSize);
            int savW = std::max(48, c.MeasureText(savStr.c_str()) + 12);
            c.DrawRoundedFill(114, 67, savW, 16, 4, t.pill);
            c.DrawTextCentered(114 + savW / 2, 71, savStr.c_str(), g.hasSave ? t.emerald : t.textSubtle, 1);

            // Save Details Card
            c.DrawRoundedRect(10, 106, 236, 56, 8, t.card, t.cardBorder);
            int bkCount = std::max(0, g.backupCount);
            char bkBuf[48];
            std::snprintf(bkBuf, sizeof(bkBuf), "Backups: %d slot%s", bkCount, bkCount == 1 ? "" : "s");
            c.BlitSprite16(18, 113, SpriteId::Backup, t);
            c.DrawText(40, 117, bkBuf, t.text, 1);

            if (g.hasMkdsEditor)
            {
                c.BlitSprite16(18, 135, SpriteId::Trophy, t);
                c.DrawText(40, 139, "Mario Kart DS Save Editor Ready", t.gold, 1);
            }
            else
            {
                c.BlitSprite16(18, 135, SpriteId::Search, t);
                c.DrawText(40, 139, "Backup, Restore & Value Search", t.textMuted, 1);
            }

            c.DrawTextClipped(12, 169, 232, g.savPath.c_str(), t.textSubtle, 1);
            c.DrawTextCentered(128, 181, "A: Open  Y: Backup  X: Del  START: Menu", t.textSubtle, 1);
        }

        if (app.toastTimer > 0 && !app.toastText.empty())
        {
            int tw = std::min(236, c.MeasureText(app.toastText.c_str()) + 24);
            int tx = (kScreenW - tw) / 2;
            c.DrawRoundedRect(tx, 162, tw, 22, 6, t.statusBar, app.toastColor);
            c.DrawTextCentered(128, 169, app.toastText.c_str(), app.toastColor, 1);
        }
    }

    // -------------------------------------------------------------------------
    // Bottom Screen Rendering
    // -------------------------------------------------------------------------
    struct HubItem
    {
        SpriteId sprite;
        const char* title;
        std::string sub;
        bool enabled;
        bool highlight;
        bool danger;
        int actionId;
    };

    std::vector<HubItem> BuildHubItems(const AppState& app)
    {
        const GameEntry& g = app.games[app.gameSel];
        int bkCount = std::max(0, g.backupCount);
        std::vector<HubItem> items;
        items.push_back({
            SpriteId::Backup,
            "Backup Save Now",
            g.hasSave ? "Create timestamped .sav snapshot" : "No .sav file found yet",
            g.hasSave, false, false, 0
        });
        char bkSub[48];
        std::snprintf(bkSub, sizeof(bkSub), "%d saved slot%s in /_pico/backups", bkCount, bkCount == 1 ? "" : "s");
        items.push_back({
            SpriteId::Restore,
            "Restore / Manage Backups",
            bkSub,
            bkCount > 0, false, false, 1
        });
        if (g.hasMkdsEditor)
        {
            items.push_back({
                SpriteId::Trophy,
                "Mario Kart DS Save Editor",
                g.hasSave ? "Unlock Drivers, Karts, Cups & 3-Star" : "Play once to create a .sav file",
                g.hasSave, true, false, 2
            });
        }
        items.push_back({
            SpriteId::Search,
            "Value Search / Patcher",
            g.hasSave ? "Find & edit 16/32-bit values in .sav" : "No .sav file found yet",
            g.hasSave, false, false, 3
        });
        items.push_back({
            SpriteId::Trash,
            "Delete Save (.sav)",
            g.hasSave ? "Erase active .sav (backups stay safe)" : "No .sav file found yet",
            g.hasSave, false, true, 4
        });
        return items;
    }

    void DrawBottomHeader(Canvas& c, const ThemePalette& t, const char* title, const char* rightBtn)
    {
        c.FillRect(0, 0, kScreenW, 24, t.statusBar);
        c.DrawHLine(0, 24, kScreenW, t.cardBorder);
        c.DrawTextClipped(10, 8, 174, title, t.text, 1);
        if (rightBtn && rightBtn[0])
        {
            int bw = c.MeasureText(rightBtn) + 14;
            c.DrawRoundedRect(kScreenW - bw - 8, 4, bw, 16, 4, t.pill, t.cardBorder);
            c.DrawTextCentered(kScreenW - bw / 2 - 8, 8, rightBtn, t.text, 1);
        }
    }

    void DrawMenuOverlay(Canvas& c, const AppState& app, const ThemePalette& t)
    {
        // Clean minimalist Menu card
        c.DrawRoundedRect(18, 26, 220, 142, 10, t.statusBar, t.cardBorderSelected);
        c.DrawText(30, 36, "Menu", t.text, 1);
        c.DrawTextRight(226, 36, "B: Close", t.textSubtle, 1);
        c.DrawHLine(28, 49, 200, t.cardBorder);

        const char* labels[4] = {
            "Appearance",
            "Show Games",
            "Rescan Folder",
            "Exit to Launcher"
        };
        const char* values[4] = {
            app.darkTheme ? "DS Dark" : "DS Light",
            app.savesOnly ? "Saves Only" : "All ROMs",
            "Refresh",
            "Quit"
        };

        for (int i = 0; i < 4; ++i)
        {
            int y = 56 + i * 26;
            bool sel = (i == app.menuSel);
            uint16_t fill = sel ? t.cardSelected : t.card;
            uint16_t border = sel ? t.cardBorderSelected : t.cardBorder;
            c.DrawRoundedRect(28, y, 200, 22, 5, fill, border);
            uint16_t lcol = (i == 3) ? t.rose : t.text;
            c.DrawText(36, y + 7, labels[i], lcol, 1);
            c.DrawTextRight(220, y + 7, values[i], i == 3 ? t.rose : t.textMuted, 1);
        }
    }

    void DrawConfirmModal(Canvas& c, const AppState& app, const ThemePalette& t)
    {
        bool isDelete = (app.confirm == ConfirmAction::DeleteBackup ||
                         app.confirm == ConfirmAction::DeleteActiveSave);
        c.DrawRoundedRect(18, 38, 220, 114, 10, t.statusBar, isDelete ? t.rose : t.sky);

        if (app.confirm == ConfirmAction::RestoreBackup)
        {
            c.BlitSprite16(120, 46, SpriteId::Restore, t);
            c.DrawTextCentered(128, 68, "Restore this backup?", t.text, 1);
            c.DrawTextCentered(128, 82, "Current .sav will be auto-backed up.", t.textMuted, 1);
        }
        else if (app.confirm == ConfirmAction::DeleteActiveSave)
        {
            c.BlitSprite16(120, 46, SpriteId::Trash, t);
            c.DrawTextCentered(128, 68, "Delete game .sav file?", t.rose, 1);
            c.DrawTextCentered(128, 82, "Backups in /_pico/backups stay safe.", t.textMuted, 1);
        }
        else
        {
            c.BlitSprite16(120, 46, SpriteId::Trash, t);
            c.DrawTextCentered(128, 68, "Delete this backup?", t.rose, 1);
            c.DrawTextCentered(128, 82, "This cannot be undone.", t.textMuted, 1);
        }

        uint16_t okFill = (app.confirmSel == 0) ? (isDelete ? t.rose : t.emerald) : t.card;
        uint16_t okBorder = (app.confirmSel == 0) ? (isDelete ? t.rose : t.emerald) : t.cardBorder;
        uint16_t okTxt = (app.confirmSel == 0) ? t.accentText : (isDelete ? t.rose : t.text);
        c.DrawRoundedRect(32, 102, 90, 24, 6, okFill, okBorder);
        c.DrawTextCentered(77, 110, isDelete ? "Delete" : "Restore", okTxt, 1);

        uint16_t caFill = (app.confirmSel == 1) ? t.cardSelected : t.card;
        c.DrawRoundedRect(134, 102, 90, 24, 6, caFill, app.confirmSel == 1 ? t.cardBorderSelected : t.cardBorder);
        c.DrawTextCentered(179, 110, "Cancel", t.text, 1);

        c.DrawTextCentered(128, 135, "Left/Right + A   |   B: Cancel", t.textSubtle, 1);
    }

    void DrawBottomScreen(Canvas& c, const AppState& app)
    {
        const auto& t = ActiveTheme(app);
        c.Clear(t.bg);

        if (!app.fatOk || app.games.empty())
        {
            DrawBottomHeader(c, t, app.savesOnly ? "Saves (0)" : "Games (0)", "Menu");
            c.DrawRoundedRect(24, 70, 208, 52, 8, t.card, t.cardBorder);
            c.DrawTextCentered(128, 86, app.savesOnly ? "No .sav files in /roms" : "No ROMs in /roms", t.textMuted, 1);
            c.DrawTextCentered(128, 102, "Tap Menu (or START) for options", t.textSubtle, 1);
            if (app.menuOpen) DrawMenuOverlay(c, app, t);
            return;
        }

        if (app.screen == Screen::Games)
        {
            char hdr[40];
            std::snprintf(hdr, sizeof(hdr), "%s (%d)",
                          app.savesOnly ? "Saves" : "Games",
                          static_cast<int>(app.games.size()));
            DrawBottomHeader(c, t, hdr, "Menu");

            // 4x3 Minimalist Icon Grid (real 32x32 DS game icons!)
            const int tileW = 54;
            const int tileH = 44;
            const int gapX = 6;
            const int gapY = 6;
            const int startX = 11;
            const int startY = 30;

            for (int r = 0; r < kGridRows; ++r)
            {
                for (int col = 0; col < kGridCols; ++col)
                {
                    int idx = (app.gameScrollRow + r) * kGridCols + col;
                    if (idx >= static_cast<int>(app.games.size())) break;

                    const auto& g = app.games[idx];
                    int x = startX + col * (tileW + gapX);
                    int y = startY + r * (tileH + gapY);
                    bool sel = (idx == app.gameSel);

                    uint16_t fill = sel ? t.cardSelected : t.card;
                    uint16_t border = sel ? t.cardBorderSelected : (g.hasMkdsEditor ? t.gold : t.cardBorder);
                    c.DrawRoundedRect(x, y, tileW, tileH, 8, fill, border);
                    if (sel)
                    {
                        // Crisp double-thickness selection outline
                        c.DrawRoundedRect(x + 1, y + 1, tileW - 2, tileH - 2, 7, fill, t.cardBorderSelected);
                    }

                    // Centered 32x32 game icon
                    if (g.hasIcon)
                    {
                        c.BlitNdsIcon32(x + (tileW - 32) / 2, y + (tileH - 32) / 2, g.iconTiles, g.iconPal);
                    }
                    else
                    {
                        c.BlitSprite16(x + (tileW - 16) / 2, y + (tileH - 16) / 2, SpriteId::Checkpoint, t);
                    }

                    // Corner badge pip: gold for MKDS Editor, emerald dot for standard .sav
                    if (g.hasMkdsEditor)
                    {
                        c.FillRect(x + tileW - 9, y + 4, 5, 5, t.gold);
                    }
                    else if (g.hasSave)
                    {
                        c.FillRect(x + tileW - 8, y + 5, 4, 4, t.emerald);
                    }
                }
            }

            // Bottom subtle footer showing selected game name + page indicator
            int totalRows = (static_cast<int>(app.games.size()) + kGridCols - 1) / kGridCols;
            c.FillRect(0, 178, kScreenW, 14, t.statusBar);
            c.DrawHLine(0, 178, kScreenW, t.cardBorder);
            c.DrawTextClipped(8, 181, 196, app.games[app.gameSel].title.c_str(), t.textMuted, 1);

            if (totalRows > kGridRows)
            {
                char pg[24];
                int curPage = (app.gameScrollRow / kGridRows) + 1;
                int maxPage = (totalRows + kGridRows - 1) / kGridRows;
                std::snprintf(pg, sizeof(pg), "%d/%d", curPage, maxPage);
                c.DrawTextRight(248, 181, pg, t.textSubtle, 1);
            }
            else
            {
                c.DrawTextRight(248, 181, "A:Open", t.textSubtle, 1);
            }
        }
        else if (app.screen == Screen::GameHub)
        {
            const auto& g = app.games[app.gameSel];
            DrawBottomHeader(c, t, g.title.c_str(), "B: Back");
            auto items = BuildHubItems(app);
            bool compact = (items.size() >= 5);
            int startY = compact ? 29 : 32;
            int stepY  = compact ? 31 : 38;
            int cardH  = compact ? 28 : 33;
            int sprOff = compact ? 6 : 8;
            int tOff   = compact ? 4 : 6;
            int sOff   = compact ? 16 : 18;

            for (size_t i = 0; i < items.size(); ++i)
            {
                int y = startY + static_cast<int>(i) * stepY;
                bool sel = (static_cast<int>(i) == app.hubSel);
                uint16_t border = sel ? t.cardBorderSelected
                                      : (items[i].highlight ? t.gold : (items[i].danger && items[i].enabled ? t.rose : t.cardBorder));
                c.DrawRoundedRect(10, y, 236, cardH, 7, sel ? t.cardSelected : t.card, border);
                c.BlitSprite16(18, y + sprOff, items[i].sprite, t);
                uint16_t titleCol = !items[i].enabled ? t.textSubtle
                                                      : (items[i].highlight ? t.gold : (items[i].danger ? t.rose : t.text));
                c.DrawTextClipped(40, y + tOff, 196, items[i].title, titleCol, 1);
                c.DrawTextClipped(40, y + sOff, 196, items[i].sub.c_str(), t.textMuted, 1);
            }
        }
        else if (app.screen == Screen::Backups)
        {
            DrawBottomHeader(c, t, "Backup Slots", "B: Back");
            if (app.backups.empty())
            {
                c.DrawRoundedRect(16, 66, 224, 54, 8, t.card, t.cardBorder);
                c.DrawTextCentered(128, 86, "No backups for this game yet.", t.textMuted, 1);
                c.DrawTextCentered(128, 100, "Press B to go back.", t.textSubtle, 1);
            }
            else
            {
                const int visible = 4;
                for (int i = 0; i < visible; ++i)
                {
                    int idx = app.backupScroll + i;
                    if (idx >= static_cast<int>(app.backups.size())) break;
                    const auto& b = app.backups[idx];
                    int y = 30 + i * 34;
                    bool sel = (idx == app.backupSel);
                    c.DrawRoundedRect(10, y, 236, 30, 6, sel ? t.cardSelected : t.card,
                                      sel ? t.cardBorderSelected : t.cardBorder);
                    c.BlitSprite16(16, y + 7, SpriteId::Restore, t);
                    std::string label = (b.isAuto ? "[AUTO] " : "") + b.displayTime;
                    c.DrawTextClipped(38, y + 6, 152, label.c_str(), t.text, 1);
                    c.DrawTextRight(238, y + 11, GameLibrary::FormatSize(b.size).c_str(), t.textMuted, 1);
                    c.DrawText(38, y + 17, "A: Restore   X: Delete", t.textSubtle, 1);
                }
            }
        }
        else if (app.screen == Screen::MkdsEditor)
        {
            DrawBottomHeader(c, t, "MKDS Unlocks", "B: Back");

            struct MkRow { SpriteId spr; const char* name; std::string badge; bool on; };
            auto st = app.mkdsSave.GetStats();
            char gpStr[16], mrStr[16];
            std::snprintf(gpStr, sizeof(gpStr), "%d/32", st.goldCups);
            std::snprintf(mrStr, sizeof(mrStr), "%d/63", st.beatenMissions);

            MkRow rows[6] = {
                { SpriteId::Crown,  "Unlock 100% Everything",   "ALL",
                  app.mkdsSave.AreAllCharsUnlocked() && app.mkdsSave.AreAllKartsUnlocked() &&
                  app.mkdsSave.AreAllCupsUnlocked() && app.mkdsSave.AreAllGrandPrixGold3Star() &&
                  app.mkdsSave.AreAllMissionsCompleted() },
                { SpriteId::Driver, "All Characters (+ R.O.B.)", app.mkdsSave.AreAllCharsUnlocked() ? "ON" : "OFF", app.mkdsSave.AreAllCharsUnlocked() },
                { SpriteId::Kart,   "All 36 Karts (All Drivers)",app.mkdsSave.AreAllKartsUnlocked() ? "ON" : "OFF", app.mkdsSave.AreAllKartsUnlocked() },
                { SpriteId::Trophy, "All Cups & 150cc Mirror",   app.mkdsSave.AreAllCupsUnlocked()  ? "ON" : "OFF", app.mkdsSave.AreAllCupsUnlocked() },
                { SpriteId::Star,   "Grand Prix: 32 Gold (3*)",  gpStr, app.mkdsSave.AreAllGrandPrixGold3Star() },
                { SpriteId::Flag,   "Mission Mode: 63 Stages",   mrStr, app.mkdsSave.AreAllMissionsCompleted() },
            };

            const int visible = 4;
            for (int i = 0; i < visible; ++i)
            {
                int idx = app.mkdsScroll + i;
                if (idx >= 6) break;
                int y = 30 + i * 32;
                bool sel = (idx == app.mkdsSel);
                c.DrawRoundedRect(10, y, 236, 28, 6, sel ? t.cardSelected : t.card,
                                  sel ? t.cardBorderSelected : t.cardBorder);
                c.BlitSprite16(16, y + 6, rows[idx].spr, t);
                c.DrawTextClipped(38, y + 10, 152, rows[idx].name, t.text, 1);

                int bw = std::max(34, c.MeasureText(rows[idx].badge.c_str()) + 10);
                c.DrawRoundedFill(240 - bw, y + 6, bw, 16, 4, rows[idx].on ? t.emerald : t.pill);
                c.DrawTextCentered(240 - bw / 2, y + 10, rows[idx].badge.c_str(),
                                   rows[idx].on ? t.accentText : t.textMuted, 1);
            }

            uint16_t saveFill = app.mkdsSave.IsDirty() ? t.emerald : t.card;
            uint16_t saveTxt = app.mkdsSave.IsDirty() ? t.accentText : t.textMuted;
            c.DrawRoundedRect(10, 162, 154, 24, 6, saveFill, app.mkdsSave.IsDirty() ? t.emerald : t.cardBorder);
            c.DrawTextCentered(87, 170, "Y: Save Changes", saveTxt, 1);

            c.DrawRoundedRect(172, 162, 74, 24, 6, t.card, t.cardBorder);
            c.DrawTextCentered(209, 170, "B: Back", t.text, 1);
        }
        else if (app.screen == Screen::ValueEditor)
        {
            DrawBottomHeader(c, t, "Value Search", app.val32Bit ? "32-bit" : "16-bit");

            if (!app.valPickingOffset)
            {
                c.DrawRoundedRect(10, 30, 236, 46, 7, t.card, t.cardBorder);
                c.DrawText(18, 37, "Search value in .sav (X: 16/32-bit):", t.textMuted, 1);
                char vbuf[32];
                std::snprintf(vbuf, sizeof(vbuf), "%lu", static_cast<unsigned long>(app.searchVal));
                c.DrawTextCentered(128, 52, vbuf, t.text, 2);

                const char* labels[6] = {"-100", "-10", "-1", "+1", "+10", "+100"};
                for (int i = 0; i < 6; ++i)
                {
                    int bx = 10 + i * 40;
                    c.DrawRoundedRect(bx, 82, 36, 22, 5, t.pill, t.cardBorder);
                    c.DrawTextCentered(bx + 18, 89, labels[i], t.text, 1);
                }

                c.DrawRoundedRect(10, 110, 236, 24, 6, t.sky, t.sky);
                c.DrawTextCentered(128, 118, "A: Search Value in .sav", t.accentText, 1);

                char mbuf[64];
                std::snprintf(mbuf, sizeof(mbuf), "Matches found: %d (tap or press Y to edit)",
                              static_cast<int>(app.valMatches.size()));
                c.DrawTextCentered(128, 146, mbuf, app.valMatches.empty() ? t.textSubtle : t.emerald, 1);
                c.DrawTextCentered(128, 166, "D-Pad Left/Right: +-1   L/R: +-100   B: Back", t.textSubtle, 1);
            }
            else
            {
                const auto& m = app.valMatches[app.valMatchSel];
                char hdr[64];
                std::snprintf(hdr, sizeof(hdr), "Match %d/%d  @ 0x%05lX",
                              app.valMatchSel + 1, static_cast<int>(app.valMatches.size()),
                              static_cast<unsigned long>(m.offset));
                c.DrawRoundedRect(10, 30, 236, 52, 7, t.card, t.sky);
                c.DrawTextCentered(128, 38, hdr, t.sky, 1);
                char vbuf[32];
                std::snprintf(vbuf, sizeof(vbuf), "%lu", static_cast<unsigned long>(app.editVal));
                c.DrawTextCentered(128, 56, vbuf, t.emerald, 2);

                const char* labels[6] = {"-100", "-10", "-1", "+1", "+10", "+100"};
                for (int i = 0; i < 6; ++i)
                {
                    int bx = 10 + i * 40;
                    c.DrawRoundedRect(bx, 88, 36, 22, 5, t.pill, t.cardBorder);
                    c.DrawTextCentered(bx + 18, 95, labels[i], t.text, 1);
                }

                c.DrawTextCentered(128, 122, "Up/Down: Change offset   Left/Right: +-1", t.textMuted, 1);

                c.DrawRoundedRect(10, 156, 154, 26, 6, t.emerald, t.emerald);
                c.DrawTextCentered(87, 165, "Y: Write Value", t.accentText, 1);

                c.DrawRoundedRect(172, 156, 74, 26, 6, t.card, t.cardBorder);
                c.DrawTextCentered(209, 165, "B: Back", t.text, 1);
            }
        }

        if (app.confirm != ConfirmAction::None)
        {
            DrawConfirmModal(c, app, t);
        }

        if (app.menuOpen)
        {
            DrawMenuOverlay(c, app, t);
        }
    }

    // -------------------------------------------------------------------------
    // Actions
    // -------------------------------------------------------------------------
    void OpenGameHub(AppState& app)
    {
        if (app.games.empty()) return;
        GameLibrary::RefreshGameSaveState(app.games[app.gameSel]);
        app.hubSel = 0;
        app.screen = Screen::GameHub;
    }

    void ExecuteHubAction(AppState& app, int actionId)
    {
        auto& g = app.games[app.gameSel];
        const auto& t = ActiveTheme(app);

        if (actionId == 0)
        {
            std::string name;
            if (GameLibrary::CreateBackup(g, false, name))
            {
                GameLibrary::RefreshGameSaveState(g);
                ShowToast(app, "Backup created!", t.emerald);
            }
            else
            {
                ShowToast(app, "Backup failed!", t.rose);
            }
        }
        else if (actionId == 1)
        {
            app.backups = GameLibrary::ListBackups(g);
            app.backupSel = 0;
            app.backupScroll = 0;
            app.confirm = ConfirmAction::None;
            app.screen = Screen::Backups;
        }
        else if (actionId == 2)
        {
            if (!GameLibrary::ReadFileAll(g.savPath, app.rawSaveBuf))
            {
                ShowToast(app, "Could not read .sav", t.rose);
                return;
            }
            std::string err;
            if (!app.mkdsSave.Load(app.rawSaveBuf.data(), app.rawSaveBuf.size(), err))
            {
                ShowToast(app, err, t.rose);
                return;
            }
            app.mkdsSel = 0;
            app.mkdsScroll = 0;
            app.screen = Screen::MkdsEditor;
        }
        else if (actionId == 3)
        {
            if (!GameLibrary::ReadFileAll(g.savPath, app.rawSaveBuf))
            {
                ShowToast(app, "Could not read .sav", t.rose);
                return;
            }
            app.valMatches.clear();
            app.valMatchSel = 0;
            app.valPickingOffset = false;
            app.screen = Screen::ValueEditor;
        }
        else if (actionId == 4)
        {
            if (g.hasSave)
            {
                app.confirm = ConfirmAction::DeleteActiveSave;
                app.confirmSel = 1; // Safe default: Cancel highlighted
            }
        }
    }

    void ApplyMkdsRow(AppState& app, int idx)
    {
        const auto& t = ActiveTheme(app);
        switch (idx)
        {
            case 0:
                app.mkdsSave.UnlockEverything100();
                ShowToast(app, "100% Unlocked! Press Y to Save.", t.gold);
                break;
            case 1:
                app.mkdsSave.SetAllCharsUnlocked(!app.mkdsSave.AreAllCharsUnlocked());
                break;
            case 2:
                app.mkdsSave.SetAllKartsUnlocked(!app.mkdsSave.AreAllKartsUnlocked());
                break;
            case 3:
                app.mkdsSave.SetAllCupsUnlocked(!app.mkdsSave.AreAllCupsUnlocked());
                break;
            case 4:
                app.mkdsSave.SetAllGrandPrixGold3Star();
                ShowToast(app, "32 Gold 3-Star Cups set!", t.gold);
                break;
            case 5:
                app.mkdsSave.SetAllMissionsCompleted();
                ShowToast(app, "All 63 Missions (3*) set!", t.gold);
                break;
            default:
                break;
        }
    }

    void SaveMkdsChanges(AppState& app)
    {
        auto& g = app.games[app.gameSel];
        const auto& t = ActiveTheme(app);
        if (!app.mkdsSave.IsDirty())
        {
            ShowToast(app, "No changes to save.", t.textMuted);
            return;
        }
        std::string bkName;
        GameLibrary::CreateBackup(g, true, bkName);

        uint32_t seed = static_cast<uint32_t>(time(nullptr)) ^ 0x5Au;
        if (!app.mkdsSave.SaveInto(app.rawSaveBuf.data(), app.rawSaveBuf.size(), seed) ||
            !GameLibrary::WriteFileSafe(g.savPath, app.rawSaveBuf.data(), app.rawSaveBuf.size()))
        {
            ShowToast(app, "Write failed! Original safe.", t.rose);
            return;
        }
        app.mkdsSave.ClearDirty();
        GameLibrary::RefreshGameSaveState(g);
        ShowToast(app, "Saved! Auto-backup created.", t.emerald);
    }

    void AdjustUint(uint32_t& v, int delta, bool is32Bit)
    {
        int64_t nv = static_cast<int64_t>(v) + delta;
        int64_t maxV = is32Bit ? 9999999LL : 65535LL;
        if (nv < 0) nv = 0;
        if (nv > maxV) nv = maxV;
        v = static_cast<uint32_t>(nv);
    }

    void ActivateMenuRow(AppState& app, int row, Canvas& topC, Canvas& botC)
    {
        const auto& t = ActiveTheme(app);
        if (row == 0)
        {
            app.darkTheme = !app.darkTheme;
            ShowToast(app, app.darkTheme ? "Theme: DS Dark" : "Theme: DS Light", ActiveTheme(app).text);
        }
        else if (row == 1)
        {
            app.savesOnly = !app.savesOnly;
            app.menuOpen = false;
            app.screen = Screen::Games;
            if (app.fatOk) RescanLibrary(app, topC, botC);
            ShowToast(app, app.savesOnly ? "Showing Saves Only" : "Showing All ROMs", t.text);
        }
        else if (row == 2)
        {
            app.menuOpen = false;
            app.screen = Screen::Games;
            if (app.fatOk) RescanLibrary(app, topC, botC);
            ShowToast(app, "Refreshed /roms!", t.emerald);
        }
        else if (row == 3)
        {
            app.running = false;
        }
    }

    void PruneDeletedSaveFromGrid(AppState& app)
    {
        if (!app.savesOnly || app.games.empty()) return;
        if (app.gameSel < 0 || app.gameSel >= static_cast<int>(app.games.size())) return;
        if (app.games[app.gameSel].hasSave) return;

        app.games.erase(app.games.begin() + app.gameSel);
        if (app.gameSel >= static_cast<int>(app.games.size()))
            app.gameSel = std::max(0, static_cast<int>(app.games.size()) - 1);
        SyncGridScroll(app);
        EnsureSelectedLoaded(app);
    }

    // -------------------------------------------------------------------------
    // Input Handling
    // -------------------------------------------------------------------------
    void HandleInput(AppState& app, uint32_t down, uint32_t rep, bool tapped, int tx, int ty, Canvas& topC, Canvas& botC)
    {
        const auto& t = ActiveTheme(app);

        // Confirmation modal takes priority over everything else
        if (app.confirm != ConfirmAction::None)
        {
            if (down & (KEY_LEFT | KEY_RIGHT)) app.confirmSel ^= 1;
            if (tapped)
            {
                if (Rect{32, 102, 90, 24}.Contains(tx, ty)) { app.confirmSel = 0; down |= KEY_A; }
                else if (Rect{134, 102, 90, 24}.Contains(tx, ty)) { down |= KEY_B; }
            }
            if (down & KEY_A)
            {
                if (app.confirmSel == 0 && !app.games.empty())
                {
                    auto& g = app.games[app.gameSel];
                    if (app.confirm == ConfirmAction::DeleteActiveSave)
                    {
                        if (GameLibrary::DeleteSave(g))
                        {
                            GameLibrary::RefreshGameSaveState(g);
                            if (app.screen == Screen::Games)
                                PruneDeletedSaveFromGrid(app);
                            ShowToast(app, "Save (.sav) deleted!", t.rose);
                        }
                        else
                        {
                            ShowToast(app, "Delete failed!", t.rose);
                        }
                    }
                    else if (!app.backups.empty())
                    {
                        if (app.confirm == ConfirmAction::RestoreBackup)
                        {
                            std::string err;
                            if (GameLibrary::RestoreBackup(g, app.backups[app.backupSel], err))
                            {
                                GameLibrary::RefreshGameSaveState(g);
                                app.backups = GameLibrary::ListBackups(g);
                                ShowToast(app, "Save restored!", t.emerald);
                            }
                            else
                            {
                                ShowToast(app, err, t.rose);
                            }
                        }
                        else if (app.confirm == ConfirmAction::DeleteBackup)
                        {
                            if (GameLibrary::DeleteBackup(app.backups[app.backupSel]))
                            {
                                GameLibrary::RefreshGameSaveState(g);
                                app.backups = GameLibrary::ListBackups(g);
                                if (app.backupSel >= static_cast<int>(app.backups.size()) && app.backupSel > 0)
                                    app.backupSel--;
                                ShowToast(app, "Backup deleted.", t.textMuted);
                            }
                        }
                    }
                }
                app.confirm = ConfirmAction::None;
            }
            else if (down & KEY_B)
            {
                app.confirm = ConfirmAction::None;
            }
            return;
        }

        // Toggle Menu modal with START
        if (down & KEY_START)
        {
            app.menuOpen = !app.menuOpen;
            app.menuSel = 0;
            return;
        }

        if (app.menuOpen)
        {
            if (rep & KEY_DOWN) app.menuSel = (app.menuSel + 1) % 4;
            if (rep & KEY_UP)   app.menuSel = (app.menuSel + 3) % 4;
            if (down & KEY_B) { app.menuOpen = false; return; }
            if (down & KEY_A) { ActivateMenuRow(app, app.menuSel, topC, botC); return; }
            if (tapped)
            {
                if (!Rect{18, 26, 220, 142}.Contains(tx, ty))
                {
                    app.menuOpen = false;
                    return;
                }
                if (ty < 50 && tx > 170) { app.menuOpen = false; return; }
                for (int i = 0; i < 4; ++i)
                {
                    if (Rect{28, 56 + i * 26, 200, 22}.Contains(tx, ty))
                    {
                        app.menuSel = i;
                        ActivateMenuRow(app, i, topC, botC);
                        return;
                    }
                }
            }
            return;
        }

        if (down & KEY_SELECT)
        {
            app.darkTheme = !app.darkTheme;
            ShowToast(app, app.darkTheme ? "Theme: DS Dark" : "Theme: DS Light", ActiveTheme(app).text);
            return;
        }

        // Top-right header button hit-test
        if (tapped && ty < 24 && tx > 184)
        {
            if (app.screen == Screen::Games || !app.fatOk || app.games.empty())
            {
                app.menuOpen = true;
                app.menuSel = 0;
                return;
            }
            else if (app.screen == Screen::ValueEditor)
            {
                app.val32Bit = !app.val32Bit;
                app.valMatches.clear();
                app.valPickingOffset = false;
                return;
            }
            else
            {
                down |= KEY_B;
            }
        }

        if (!app.fatOk || app.games.empty())
            return;

        if (app.screen == Screen::Games)
        {
            int count = static_cast<int>(app.games.size());
            int prevSel = app.gameSel;

            if (rep & KEY_RIGHT) app.gameSel = std::min(count - 1, app.gameSel + 1);
            if (rep & KEY_LEFT)  app.gameSel = std::max(0, app.gameSel - 1);
            if (rep & KEY_DOWN)  app.gameSel = std::min(count - 1, app.gameSel + kGridCols);
            if (rep & KEY_UP)    app.gameSel = std::max(0, app.gameSel - kGridCols);
            if (rep & KEY_R)     app.gameSel = std::min(count - 1, app.gameSel + kGridPerPage);
            if (rep & KEY_L)     app.gameSel = std::max(0, app.gameSel - kGridPerPage);

            if (tapped && tx >= 11 && ty >= 30 && ty < 176)
            {
                const int tileW = 54, tileH = 44, gapX = 6, gapY = 6, startX = 11, startY = 30;
                int col = (tx - startX) / (tileW + gapX);
                int row = (ty - startY) / (tileH + gapY);
                if (col >= 0 && col < kGridCols && row >= 0 && row < kGridRows)
                {
                    int localX = (tx - startX) % (tileW + gapX);
                    int localY = (ty - startY) % (tileH + gapY);
                    int idx = (app.gameScrollRow + row) * kGridCols + col;
                    if (localX >= 0 && localX < tileW && localY >= 0 && localY < tileH && idx < count)
                    {
                        if (idx == app.gameSel)
                        {
                            OpenGameHub(app);
                            return;
                        }
                        else
                        {
                            app.gameSel = idx;
                        }
                    }
                }
            }

            if (app.gameSel != prevSel)
            {
                SyncGridScroll(app);
                EnsureSelectedLoaded(app);
            }

            if (down & KEY_Y)
            {
                // 1-tap Quick Backup right from the icon grid!
                auto& g = app.games[app.gameSel];
                std::string name;
                if (g.hasSave && GameLibrary::CreateBackup(g, false, name))
                {
                    GameLibrary::RefreshGameSaveState(g);
                    ShowToast(app, "Quick backup saved!", t.emerald);
                }
                else
                {
                    ShowToast(app, g.hasSave ? "Backup failed!" : "No .sav to back up", t.rose);
                }
            }
            else if (down & KEY_X)
            {
                // Safe confirmation to delete active .sav right from the icon grid
                auto& g = app.games[app.gameSel];
                if (g.hasSave)
                {
                    app.confirm = ConfirmAction::DeleteActiveSave;
                    app.confirmSel = 1; // Safe default: Cancel highlighted
                }
                else
                {
                    ShowToast(app, "No .sav to delete", t.textMuted);
                }
            }
            else if (down & KEY_A)
            {
                OpenGameHub(app);
            }
        }
        else if (app.screen == Screen::GameHub)
        {
            auto items = BuildHubItems(app);
            int n = static_cast<int>(items.size());
            if (app.hubSel >= n) app.hubSel = n - 1;
            if (rep & KEY_DOWN) app.hubSel = (app.hubSel + 1) % n;
            if (rep & KEY_UP)   app.hubSel = (app.hubSel - 1 + n) % n;

            bool compact = (n >= 5);
            int startY = compact ? 29 : 32;
            int stepY  = compact ? 31 : 38;
            int cardH  = compact ? 28 : 33;

            if (tapped && ty >= startY)
            {
                int row = (ty - startY) / stepY;
                int localY = (ty - startY) % stepY;
                if (row >= 0 && row < n && localY < cardH)
                {
                    app.hubSel = row;
                    if (items[row].enabled) ExecuteHubAction(app, items[row].actionId);
                }
            }
            if ((down & KEY_A) && items[app.hubSel].enabled)
            {
                ExecuteHubAction(app, items[app.hubSel].actionId);
            }
            if (down & KEY_B)
            {
                PruneDeletedSaveFromGrid(app);
                app.screen = Screen::Games;
            }
        }
        else if (app.screen == Screen::Backups)
        {
            int n = static_cast<int>(app.backups.size());
            if (n > 0)
            {
                if (rep & KEY_DOWN) app.backupSel = (app.backupSel + 1) % n;
                if (rep & KEY_UP)   app.backupSel = (app.backupSel - 1 + n) % n;
                if (app.backupSel < app.backupScroll) app.backupScroll = app.backupSel;
                if (app.backupSel >= app.backupScroll + 4) app.backupScroll = app.backupSel - 3;

                if (tapped && ty >= 30)
                {
                    int row = (ty - 30) / 34;
                    int idx = app.backupScroll + row;
                    if (row >= 0 && row < 4 && idx < n)
                    {
                        if (idx == app.backupSel)
                        {
                            app.confirm = ConfirmAction::RestoreBackup;
                            app.confirmSel = 0;
                        }
                        else
                        {
                            app.backupSel = idx;
                        }
                    }
                }
                if (down & KEY_A) { app.confirm = ConfirmAction::RestoreBackup; app.confirmSel = 0; }
                if (down & KEY_X) { app.confirm = ConfirmAction::DeleteBackup;  app.confirmSel = 1; }
            }
            if (down & KEY_B) app.screen = Screen::GameHub;
        }
        else if (app.screen == Screen::MkdsEditor)
        {
            if (rep & KEY_DOWN) app.mkdsSel = (app.mkdsSel + 1) % 6;
            if (rep & KEY_UP)   app.mkdsSel = (app.mkdsSel - 1 + 6) % 6;
            if (app.mkdsSel < app.mkdsScroll) app.mkdsScroll = app.mkdsSel;
            if (app.mkdsSel >= app.mkdsScroll + 4) app.mkdsScroll = app.mkdsSel - 3;

            if (tapped)
            {
                if (Rect{10, 162, 154, 24}.Contains(tx, ty)) { SaveMkdsChanges(app); return; }
                if (Rect{172, 162, 74, 24}.Contains(tx, ty)) { app.screen = Screen::GameHub; return; }
                if (ty >= 30 && ty < 158)
                {
                    int row = (ty - 30) / 32;
                    int idx = app.mkdsScroll + row;
                    if (row >= 0 && row < 4 && idx < 6)
                    {
                        app.mkdsSel = idx;
                        ApplyMkdsRow(app, idx);
                    }
                }
            }
            if (down & KEY_A) ApplyMkdsRow(app, app.mkdsSel);
            if (down & KEY_Y) SaveMkdsChanges(app);
            if (down & KEY_B) app.screen = Screen::GameHub;
        }
        else if (app.screen == Screen::ValueEditor)
        {
            const int deltas[6] = {-100, -10, -1, 1, 10, 100};
            if (!app.valPickingOffset)
            {
                if (down & KEY_X) { app.val32Bit = !app.val32Bit; app.valMatches.clear(); }
                if (rep & KEY_LEFT)  AdjustUint(app.searchVal, -1, app.val32Bit);
                if (rep & KEY_RIGHT) AdjustUint(app.searchVal, 1, app.val32Bit);
                if (rep & KEY_L)     AdjustUint(app.searchVal, -100, app.val32Bit);
                if (rep & KEY_R)     AdjustUint(app.searchVal, 100, app.val32Bit);

                if (tapped)
                {
                    for (int i = 0; i < 6; ++i)
                    {
                        if (Rect{10 + i * 40, 82, 36, 22}.Contains(tx, ty))
                            AdjustUint(app.searchVal, deltas[i], app.val32Bit);
                    }
                    if (Rect{10, 110, 236, 24}.Contains(tx, ty)) down |= KEY_A;
                    if (ty >= 140 && ty < 162 && !app.valMatches.empty()) down |= KEY_Y;
                }
                if (down & KEY_A)
                {
                    app.valMatches = ValueSearch::Find(app.rawSaveBuf, app.searchVal, app.val32Bit, 64);
                    app.valMatchSel = 0;
                    if (app.valMatches.empty())
                        ShowToast(app, "No matches found.", t.textMuted);
                    else
                    {
                        app.editVal = app.valMatches[0].value;
                        char msg[40];
                        std::snprintf(msg, sizeof(msg), "Found %d match(es)! Press Y.", static_cast<int>(app.valMatches.size()));
                        ShowToast(app, msg, t.emerald);
                    }
                }
                if ((down & KEY_Y) && !app.valMatches.empty())
                {
                    app.editVal = app.valMatches[app.valMatchSel].value;
                    app.valPickingOffset = true;
                }
                if (down & KEY_B) app.screen = Screen::GameHub;
            }
            else
            {
                int nm = static_cast<int>(app.valMatches.size());
                if (rep & KEY_DOWN) { app.valMatchSel = (app.valMatchSel + 1) % nm; app.editVal = app.valMatches[app.valMatchSel].value; }
                if (rep & KEY_UP)   { app.valMatchSel = (app.valMatchSel - 1 + nm) % nm; app.editVal = app.valMatches[app.valMatchSel].value; }
                if (rep & KEY_LEFT)  AdjustUint(app.editVal, -1, app.val32Bit);
                if (rep & KEY_RIGHT) AdjustUint(app.editVal, 1, app.val32Bit);
                if (rep & KEY_L)     AdjustUint(app.editVal, -100, app.val32Bit);
                if (rep & KEY_R)     AdjustUint(app.editVal, 100, app.val32Bit);

                if (tapped)
                {
                    for (int i = 0; i < 6; ++i)
                    {
                        if (Rect{10 + i * 40, 88, 36, 22}.Contains(tx, ty))
                            AdjustUint(app.editVal, deltas[i], app.val32Bit);
                    }
                    if (Rect{10, 156, 154, 26}.Contains(tx, ty)) down |= KEY_Y;
                    if (Rect{172, 156, 74, 26}.Contains(tx, ty)) down |= KEY_B;
                }

                if (down & KEY_Y)
                {
                    auto& g = app.games[app.gameSel];
                    std::string bk;
                    GameLibrary::CreateBackup(g, true, bk);
                    auto off = app.valMatches[app.valMatchSel].offset;
                    ValueSearch::WriteAt(app.rawSaveBuf, off, app.editVal, app.val32Bit);
                    if (GameLibrary::WriteFileSafe(g.savPath, app.rawSaveBuf.data(), app.rawSaveBuf.size()))
                    {
                        app.valMatches[app.valMatchSel].value = app.editVal;
                        GameLibrary::RefreshGameSaveState(g);
                        ShowToast(app, "Value written (+ backup)!", t.emerald);
                    }
                    else
                    {
                        ShowToast(app, "Write failed!", t.rose);
                    }
                }
                if (down & KEY_B) app.valPickingOffset = false;
            }
        }
    }
}

int main(int argc, char** argv)
{
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    lcdMainOnBottom();

    gBotBgId = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    gTopBgId = bgInitSub(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);

    keysSetRepeat(22, 6);

    Canvas topCanvas(gTopBackBuf);
    Canvas botCanvas(gBotBackBuf);

    // Show immediate splash before SD mount & fast save scan (never a black screen!)
    DrawLoadingSplash(topCanvas, botCanvas, true, "Scanning saves...");

    AppState app;
    app.userName = ReadConsoleUserName();
    app.fatOk = fatInitDefault();

    if (app.fatOk)
    {
        GameLibrary::InitDrivePrefix();
        AppConfig cfg = GameLibrary::LoadPicoConfig();
        app.darkTheme = cfg.darkTheme;
        app.gamesFolder = cfg.gamesFolder;
        if (!app.darkTheme)
            DrawLoadingSplash(topCanvas, botCanvas, false, "Scanning saves...");
        app.games = GameLibrary::ScanGames(app.gamesFolder, app.savesOnly);
        EnsureSelectedLoaded(app);
    }

    while (app.running)
    {
        scanKeys();
        uint32_t down = keysDown();
        uint32_t rep = keysDownRepeat();
        touchPosition touch{};
        bool tapped = (down & KEY_TOUCH) != 0;
        if (tapped) touchRead(&touch);

        HandleInput(app, down, rep, tapped, touch.px, touch.py, topCanvas, botCanvas);

        if (app.toastTimer > 0) app.toastTimer--;

        DrawTopScreen(topCanvas, app);
        DrawBottomScreen(botCanvas, app);
        FlushScreens();
    }

    return 0;
}
