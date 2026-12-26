#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace editors
{
    // Mario Kart DS save structures & crypto based on XorTroll/mkds-re (MIT License).
    // Supports all retail regions (AMCE, AMCP, AMCJ, AMCK) and patched/translated ROMs.
    namespace mkds
    {
        constexpr uint32_t kMagicMKDS = 0x53444B4Du; // "MKDS"
        constexpr uint32_t kMagicSV10 = 0x30315653u; // "SV10"
        constexpr uint32_t kMagicNKSY = 0x59534B4Eu; // "NKSY"
        constexpr uint32_t kMagicNKEM = 0x4D454B4Eu; // "NKEM"
        constexpr uint32_t kMagicNKGP = 0x50474B4Eu; // "NKGP"
        constexpr uint32_t kMagicNKMR = 0x524D4B4Eu; // "NKMR"

        constexpr size_t kOffsetHeader     = 0x0000;
        constexpr size_t kOffsetEmblem     = 0x0100;
        constexpr size_t kOffsetGrandPrix  = 0x0400;
        constexpr size_t kOffsetMissionRun = 0x1E00;
        constexpr size_t kMinSaveSize      = 0x2000;

        enum SecretFlag : uint32_t
        {
            Flag_Cup_MushroomFlower_50cc     = 0,
            Flag_Cup_MushroomFlower_100cc    = 1,
            Flag_Cup_MushroomFlower_150cc    = 2,
            Flag_Cup_MushroomFlower_Mirror   = 3,
            Flag_Cup_Star_50cc               = 4,
            Flag_Cup_Star_100cc              = 5,
            Flag_Cup_Star_150cc              = 6,
            Flag_Cup_Star_Mirror             = 7,
            Flag_Cup_ShellBanana_50cc        = 8,
            Flag_Cup_ShellBanana_100cc       = 9,
            Flag_Cup_ShellBanana_150cc       = 10,
            Flag_Cup_ShellBanana_Mirror      = 11,
            Flag_Cup_Leaf_50cc               = 12,
            Flag_Cup_Leaf_100cc              = 13,
            Flag_Cup_Leaf_150cc              = 14,
            Flag_Cup_Leaf_Mirror             = 15,
            Flag_Cup_SpecialLightning_150cc  = 16,
            Flag_ExtraKart_Basic             = 17,
            Flag_ExtraKart_Medium            = 18,
            Flag_ExtraKart_Total             = 19,
            Flag_Char_DryBones               = 20,
            Flag_Char_Daisy                  = 21,
            Flag_Char_Waluigi                = 22,
            Flag_Char_ROB                    = 23,
            Flag_Unk24                       = 24,
            Flag_Ending_AllCups              = 25,
            Flag_Ending_AllMissions          = 26,
        };

        constexpr uint32_t kMaskAllCupsAndMirror = 0x0001FFFFu | (1u << Flag_Ending_AllCups);
        constexpr uint32_t kMaskAllKarts =
            (1u << Flag_ExtraKart_Basic) | (1u << Flag_ExtraKart_Medium) | (1u << Flag_ExtraKart_Total);
        constexpr uint32_t kMaskAllChars =
            (1u << Flag_Char_DryBones) | (1u << Flag_Char_Daisy) | (1u << Flag_Char_Waluigi) | (1u << Flag_Char_ROB);

        enum Rank : uint8_t
        {
            Rank_E = 0,
            Rank_D = 1,
            Rank_C = 2,
            Rank_B = 3,
            Rank_A = 4,
            Rank_Star1 = 5,
            Rank_Star2 = 6,
            Rank_Star3 = 7,
        };

        enum CupResult : uint8_t
        {
            CupResult_Gold = 0,
            CupResult_Silver = 1,
            CupResult_Bronze = 2,
            CupResult_Lost = 3,
        };

        struct __attribute__((packed)) SaveDataHeader
        {
            uint32_t magic_mkds;
            uint32_t magic_sv10;
            uint32_t magic_nksy;
            uint16_t nickname[10];
            uint32_t secret_unlock_flags;
            uint8_t  rest[0x100 - 0x24];
        };
        static_assert(sizeof(SaveDataHeader) == 0x100);

        struct __attribute__((packed)) SaveDataEmblem
        {
            uint32_t magic_nkem;
            uint32_t has_emblem;
            uint8_t  emblem_data[512];
            uint32_t rest[62];
        };
        static_assert(sizeof(SaveDataEmblem) == 0x300);

        struct __attribute__((packed)) GrandPrixCupRecord
        {
            uint8_t  valid_and_char; // bit 0: valid, bits 1..7: character_id
            uint8_t  kart_id;
            uint8_t  points;
            uint8_t  rank;
            uint8_t  cup_res;
            uint8_t  time_packed[3];
            uint16_t nickname[10];
        };
        static_assert(sizeof(GrandPrixCupRecord) == 0x1C);

        struct __attribute__((packed)) SaveDataGrandPrix
        {
            uint32_t magic_nkgp;
            GrandPrixCupRecord entries[4][8]; // [cc 0..3][cup 0..7]
            uint32_t rest[31];
        };
        static_assert(sizeof(SaveDataGrandPrix) == 0x400);

        struct __attribute__((packed)) MissionStageEntry
        {
            uint8_t beaten_and_rank; // bit 0: beaten, bits 1..7: rank
        };
        static_assert(sizeof(MissionStageEntry) == 1);

        struct __attribute__((packed)) SaveDataMissionRun
        {
            uint32_t magic_nkmr;
            MissionStageEntry levels[7][9];
            uint8_t rest[189];
        };
        static_assert(sizeof(SaveDataMissionRun) == 0x100);

        struct Stats
        {
            std::string nickname;
            bool hasEmblem = false;
            int unlockedChars = 8;    // 8 base + 4 unlockable = 12
            int kartTier = 0;         // 0..3 (3 = all 36 karts)
            bool allCupsMirror = false;
            int goldCups = 0;         // 0..32
            int threeStarCups = 0;    // 0..32
            int beatenMissions = 0;   // 0..63
        };

        uint16_t ComputeCrc(const void* ptr, size_t size);
        bool DecryptSection(const void* saveBase, void* outSection, size_t offset, size_t size, bool skipFirst8, uint32_t magic);
        void EncryptSection(void* saveBase, const void* inSection, size_t offset, size_t size, bool skipFirst8, uint32_t randIdx0);

        class MkdsSave
        {
        public:
            bool Load(const uint8_t* rawSave, size_t size, std::string& outError);
            bool SaveInto(uint8_t* rawSave, size_t size, uint32_t seed = 7) const;

            Stats GetStats() const;
            const uint8_t* GetEmblemData() const { return _emblem.emblem_data; }
            bool HasEmblem() const { return _emblemLoaded && _emblem.has_emblem != 0; }

            bool AreAllCharsUnlocked() const;
            bool AreAllKartsUnlocked() const;
            bool AreAllCupsUnlocked() const;
            bool AreAllGrandPrixGold3Star() const;
            bool AreAllMissionsCompleted() const;

            void SetAllCharsUnlocked(bool enabled);
            void SetAllKartsUnlocked(bool enabled);
            void SetAllCupsUnlocked(bool enabled);
            void SetAllGrandPrixGold3Star();
            void SetAllMissionsCompleted();
            void UnlockEverything100();

            bool IsDirty() const { return _dirty; }
            void ClearDirty() { _dirty = false; }

        private:
            SaveDataHeader _header{};
            SaveDataEmblem _emblem{};
            SaveDataGrandPrix _gp{};
            SaveDataMissionRun _mr{};
            bool _loaded = false;
            bool _emblemLoaded = false;
            bool _gpLoaded = false;
            bool _mrLoaded = false;
            bool _dirty = false;
        };
    }
}
