#include "MkdsSave.h"
#include <cstring>

namespace editors::mkds
{
    namespace
    {
        constexpr uint16_t kCrcPoly = 0x1021u;

        constexpr uint32_t kTable0[29] = {
            0xB6F2BA0Cu, 0x1A88BEF7u, 0x0DDC276Bu, 0xB000F810u, 0x6D254A35u,
            0x4C69572Cu, 0x0E49CFC2u, 0xA4391D94u, 0x98E199E1u, 0x10F88349u,
            0xA7CCE380u, 0xF4287C11u, 0x93857987u, 0xF1F1171Fu, 0x3487B1FAu,
            0x65B88727u, 0xA1711A9Cu, 0x2338B1FEu, 0xF742B4DFu, 0xA33235ECu,
            0x5350D303u, 0xC9C1BE55u, 0xC4FD2E1Du, 0x8039E1DBu, 0xB6386F71u,
            0x34CBB389u, 0x1224001Au, 0x59CDEA11u, 0x5371F238u
        };
        constexpr uint32_t kTableA[19] = {
            0x83F3E485u, 0x1F854511u, 0x33FAE87Bu, 0xA6949A1Eu, 0xDB1DA3C5u,
            0xD5986A2Fu, 0xAF6CC662u, 0xFB04BD0Fu, 0x573F3084u, 0xDFB9A74Fu,
            0xF60A05B6u, 0xDF57E7C7u, 0x11723659u, 0x8EAE9859u, 0xE08EB664u,
            0xD310802Au, 0x498B2FA5u, 0x555452F1u, 0xE5575C26u
        };
        constexpr uint32_t kTableB[11] = {
            0xC0A2CFB9u, 0xFCA4F59Au, 0xD87E2588u, 0xB615DD30u, 0xEACC91EEu,
            0xB6A8F95Du, 0x7BD8B080u, 0xCEC11555u, 0x59CEF8CEu, 0xFFF88DB3u,
            0xA867F2A3u
        };
        constexpr uint32_t kTableC[17] = {
            0x54E85EA2u, 0xDE7CE656u, 0xD25261B4u, 0x401D1EC4u, 0x220DECE2u,
            0x1F0CF6F4u, 0x7176B2A6u, 0x58D602ECu, 0x859D5B49u, 0xE5258B0Cu,
            0xB31A2910u, 0x2DDE04B1u, 0xEEEFA031u, 0x5B852490u, 0x44AD6965u,
            0x8E3206A5u, 0x5E22B868u
        };

        inline uint32_t EncDec32(uint32_t val, uint32_t i0, uint32_t iA, uint32_t iB, uint32_t iC)
        {
            return val ^ (kTable0[i0] + kTableA[iA] + kTableB[iB] + kTableC[iC]);
        }

        inline uint16_t Swap16(uint16_t v)
        {
            return static_cast<uint16_t>((v >> 8) | (v << 8));
        }

        uint32_t FindTable0Index(uint32_t encVal, uint32_t decVal)
        {
            for (uint32_t i = 0; i < 29u; ++i)
            {
                if (decVal == EncDec32(encVal, i, 0, 0, 0))
                    return i;
            }
            return 0xFFFFFFFFu;
        }

        void StepIndices(uint32_t& i0, uint32_t& iA, uint32_t& iB, uint32_t& iC)
        {
            if (++iB >= 11u)
            {
                iB = 0;
                if (++iC >= 17u)
                {
                    iC = 0;
                    if (++iA >= 19u)
                    {
                        iA = 0;
                        if (++i0 >= 29u) i0 = 0;
                    }
                }
            }
        }

        bool VerifySectionCrc(void* sectionPtr, size_t size)
        {
            uint8_t* bytes = reinterpret_cast<uint8_t*>(sectionPtr);
            uint16_t storedBe = 0;
            std::memcpy(&storedBe, bytes + size - 2, 2);
            uint16_t stored = Swap16(storedBe);

            uint32_t savedTail = 0;
            std::memcpy(&savedTail, bytes + size - 4, 4);
            std::memset(bytes + size - 4, 0, 4);

            uint16_t calc = ComputeCrc(bytes, size);
            std::memcpy(bytes + size - 4, &savedTail, 4);
            return calc == stored;
        }

        void UpdateSectionCrc(void* sectionPtr, size_t size)
        {
            uint8_t* bytes = reinterpret_cast<uint8_t*>(sectionPtr);
            std::memset(bytes + size - 4, 0, 4);
            uint16_t crc = ComputeCrc(bytes, size);
            uint16_t tickStub = 0x1234u;
            uint16_t crcBe = Swap16(crc);
            std::memcpy(bytes + size - 4, &tickStub, 2);
            std::memcpy(bytes + size - 2, &crcBe, 2);
        }
    }

    uint16_t ComputeCrc(const void* ptr, size_t size)
    {
        uint32_t cur = 0;
        const uint8_t* p = reinterpret_cast<const uint8_t*>(ptr);
        for (size_t off = 0; off < size; ++off)
        {
            uint8_t b = p[off];
            for (int i = 0; i < 8; ++i)
            {
                if ((cur & 0x8000u) != 0)
                    cur = ((2u * cur) & 0xFFFFu) ^ kCrcPoly;
                else
                    cur = (2u * cur) & 0xFFFFu;

                if ((b & 0x80u) != 0)
                    cur = (cur & 0xFFFFu) ^ 1u;

                b = static_cast<uint8_t>(b << 1);
            }
        }
        return static_cast<uint16_t>(cur & 0xFFFFu);
    }

    bool DecryptSection(const void* saveBase, void* outSection, size_t offset, size_t size, bool skipFirst8, uint32_t magic)
    {
        std::memcpy(outSection, reinterpret_cast<const uint8_t*>(saveBase) + offset, size);
        uint32_t* words = reinterpret_cast<uint32_t*>(outSection);
        size_t wordCount = size / 4;
        if (skipFirst8)
        {
            words += 2;
            wordCount -= 2;
        }
        uint32_t i0 = FindTable0Index(words[0], magic);
        if (i0 == 0xFFFFFFFFu)
            return false;
        uint32_t iA = 0, iB = 0, iC = 0;
        for (size_t w = 0; w < wordCount; ++w)
        {
            words[w] = EncDec32(words[w], i0, iA, iB, iC);
            StepIndices(i0, iA, iB, iC);
        }
        return true;
    }

    void EncryptSection(void* saveBase, const void* inSection, size_t offset, size_t size, bool skipFirst8, uint32_t randIdx0)
    {
        uint8_t* dst = reinterpret_cast<uint8_t*>(saveBase) + offset;
        std::memcpy(dst, inSection, size);
        uint32_t* words = reinterpret_cast<uint32_t*>(dst);
        size_t wordCount = size / 4;
        if (skipFirst8)
        {
            words += 2;
            wordCount -= 2;
        }
        uint32_t i0 = randIdx0 % 29u;
        uint32_t iA = 0, iB = 0, iC = 0;
        for (size_t w = 0; w < wordCount; ++w)
        {
            words[w] = EncDec32(words[w], i0, iA, iB, iC);
            StepIndices(i0, iA, iB, iC);
        }
    }

    bool MkdsSave::Load(const uint8_t* rawSave, size_t size, std::string& outError)
    {
        _loaded = _emblemLoaded = _gpLoaded = _mrLoaded = _dirty = false;
        if (!rawSave || size < kMinSaveSize)
        {
            outError = "Save file too small for MKDS";
            return false;
        }

        uint32_t m0 = 0, m1 = 0;
        std::memcpy(&m0, rawSave, 4);
        std::memcpy(&m1, rawSave + 4, 4);
        if (m0 != kMagicMKDS || m1 != kMagicSV10)
        {
            outError = "Not a valid MKDS save (missing MKDS/SV10)";
            return false;
        }

        if (!DecryptSection(rawSave, &_header, kOffsetHeader, sizeof(_header), true, kMagicNKSY) ||
            !VerifySectionCrc(&_header, sizeof(_header)))
        {
            outError = "Failed to decrypt/verify MKDS header";
            return false;
        }

        if (DecryptSection(rawSave, &_emblem, kOffsetEmblem, sizeof(_emblem), false, kMagicNKEM) &&
            VerifySectionCrc(&_emblem, sizeof(_emblem)))
        {
            _emblemLoaded = true;
        }

        if (DecryptSection(rawSave, &_gp, kOffsetGrandPrix, sizeof(_gp), false, kMagicNKGP) &&
            VerifySectionCrc(&_gp, sizeof(_gp)))
        {
            _gpLoaded = true;
        }

        if (DecryptSection(rawSave, &_mr, kOffsetMissionRun, sizeof(_mr), false, kMagicNKMR) &&
            VerifySectionCrc(&_mr, sizeof(_mr)))
        {
            _mrLoaded = true;
        }

        _loaded = true;
        return true;
    }

    bool MkdsSave::SaveInto(uint8_t* rawSave, size_t size, uint32_t seed) const
    {
        if (!_loaded || !rawSave || size < kMinSaveSize)
            return false;

        SaveDataHeader hdrCopy = _header;
        UpdateSectionCrc(&hdrCopy, sizeof(hdrCopy));
        EncryptSection(rawSave, &hdrCopy, kOffsetHeader, sizeof(hdrCopy), true, seed % 29u);

        if (_gpLoaded)
        {
            SaveDataGrandPrix gpCopy = _gp;
            UpdateSectionCrc(&gpCopy, sizeof(gpCopy));
            EncryptSection(rawSave, &gpCopy, kOffsetGrandPrix, sizeof(gpCopy), false, (seed + 3u) % 29u);
        }

        if (_mrLoaded)
        {
            SaveDataMissionRun mrCopy = _mr;
            UpdateSectionCrc(&mrCopy, sizeof(mrCopy));
            EncryptSection(rawSave, &mrCopy, kOffsetMissionRun, sizeof(mrCopy), false, (seed + 7u) % 29u);
        }

        return true;
    }

    Stats MkdsSave::GetStats() const
    {
        Stats s;
        if (!_loaded) return s;

        for (int i = 0; i < 10; ++i)
        {
            uint16_t ch = _header.nickname[i];
            if (ch == 0) break;
            s.nickname.push_back((ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '?');
        }
        if (s.nickname.empty()) s.nickname = "Racer";

        s.hasEmblem = HasEmblem();

        uint32_t f = _header.secret_unlock_flags;
        s.unlockedChars = 8;
        if (f & (1u << Flag_Char_DryBones)) s.unlockedChars++;
        if (f & (1u << Flag_Char_Daisy))    s.unlockedChars++;
        if (f & (1u << Flag_Char_Waluigi))  s.unlockedChars++;
        if (f & (1u << Flag_Char_ROB))      s.unlockedChars++;

        if (f & (1u << Flag_ExtraKart_Total))       s.kartTier = 3;
        else if (f & (1u << Flag_ExtraKart_Medium)) s.kartTier = 2;
        else if (f & (1u << Flag_ExtraKart_Basic))  s.kartTier = 1;
        else                                        s.kartTier = 0;

        s.allCupsMirror = (f & kMaskAllCupsAndMirror) == kMaskAllCupsAndMirror;

        if (_gpLoaded)
        {
            for (int cc = 0; cc < 4; ++cc)
            {
                for (int cup = 0; cup < 8; ++cup)
                {
                    const auto& e = _gp.entries[cc][cup];
                    if ((e.valid_and_char & 1u) != 0)
                    {
                        if (e.cup_res == CupResult_Gold) s.goldCups++;
                        if (e.rank == Rank_Star3) s.threeStarCups++;
                    }
                }
            }
        }

        if (_mrLoaded)
        {
            for (int lv = 0; lv < 7; ++lv)
            {
                for (int st = 0; st < 9; ++st)
                {
                    if ((_mr.levels[lv][st].beaten_and_rank & 1u) != 0)
                        s.beatenMissions++;
                }
            }
        }

        return s;
    }

    bool MkdsSave::AreAllCharsUnlocked() const
    {
        return (_header.secret_unlock_flags & kMaskAllChars) == kMaskAllChars;
    }

    bool MkdsSave::AreAllKartsUnlocked() const
    {
        return (_header.secret_unlock_flags & kMaskAllKarts) == kMaskAllKarts;
    }

    bool MkdsSave::AreAllCupsUnlocked() const
    {
        return (_header.secret_unlock_flags & kMaskAllCupsAndMirror) == kMaskAllCupsAndMirror;
    }

    bool MkdsSave::AreAllGrandPrixGold3Star() const
    {
        return GetStats().goldCups == 32 && GetStats().threeStarCups == 32;
    }

    bool MkdsSave::AreAllMissionsCompleted() const
    {
        return GetStats().beatenMissions == 63;
    }

    void MkdsSave::SetAllCharsUnlocked(bool enabled)
    {
        if (enabled) _header.secret_unlock_flags |= kMaskAllChars;
        else         _header.secret_unlock_flags &= ~kMaskAllChars;
        _dirty = true;
    }

    void MkdsSave::SetAllKartsUnlocked(bool enabled)
    {
        if (enabled) _header.secret_unlock_flags |= kMaskAllKarts;
        else         _header.secret_unlock_flags &= ~kMaskAllKarts;
        _dirty = true;
    }

    void MkdsSave::SetAllCupsUnlocked(bool enabled)
    {
        if (enabled) _header.secret_unlock_flags |= kMaskAllCupsAndMirror;
        else         _header.secret_unlock_flags &= ~kMaskAllCupsAndMirror;
        _dirty = true;
    }

    void MkdsSave::SetAllGrandPrixGold3Star()
    {
        if (!_gpLoaded) return;
        for (int cc = 0; cc < 4; ++cc)
        {
            for (int cup = 0; cup < 8; ++cup)
            {
                auto& e = _gp.entries[cc][cup];
                bool wasValid = (e.valid_and_char & 1u) != 0;
                if (!wasValid)
                {
                    e.valid_and_char = 1u | (0u << 1); // valid=1, Mario (0)
                    e.kart_id = 2;                     // B Dasher
                    e.time_packed[0] = 6;              // 06:00.000
                    e.time_packed[1] = 0;
                    e.time_packed[2] = 0;
                    std::memcpy(e.nickname, _header.nickname, sizeof(e.nickname));
                }
                e.points = 40;
                e.rank = Rank_Star3;
                e.cup_res = CupResult_Gold;
            }
        }
        _header.secret_unlock_flags |= kMaskAllCupsAndMirror;
        _dirty = true;
    }

    void MkdsSave::SetAllMissionsCompleted()
    {
        if (!_mrLoaded) return;
        for (int lv = 0; lv < 7; ++lv)
        {
            for (int st = 0; st < 9; ++st)
            {
                _mr.levels[lv][st].beaten_and_rank = static_cast<uint8_t>(1u | (Rank_Star3 << 1));
            }
        }
        _header.secret_unlock_flags |= (1u << Flag_Ending_AllMissions);
        _dirty = true;
    }

    void MkdsSave::UnlockEverything100()
    {
        SetAllCharsUnlocked(true);
        SetAllKartsUnlocked(true);
        SetAllCupsUnlocked(true);
        SetAllGrandPrixGold3Star();
        SetAllMissionsCompleted();
    }
}
