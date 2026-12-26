#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../source/editors/MkdsSave.h"
#include "../source/editors/ValueSearch.h"

using namespace editors::mkds;

static void MakeSyntheticValidMkdsSave(std::vector<uint8_t>& raw)
{
    raw.assign(0x40000, 0xFF);

    SaveDataHeader hdr{};
    hdr.magic_mkds = kMagicMKDS;
    hdr.magic_sv10 = kMagicSV10;
    hdr.magic_nksy = kMagicNKSY;
    const char* name = "Yuji";
    for (int i = 0; name[i]; ++i) hdr.nickname[i] = static_cast<uint16_t>(name[i]);
    hdr.secret_unlock_flags = 0x00000001u; // Only 50cc Mushroom/Flower

    SaveDataEmblem em{};
    em.magic_nkem = kMagicNKEM;
    em.has_emblem = 1;
    em.emblem_data[0] = 0x55; // red pixels

    SaveDataGrandPrix gp{};
    gp.magic_nkgp = kMagicNKGP;

    SaveDataMissionRun mr{};
    mr.magic_nkmr = kMagicNKMR;

    auto stampCrc = [](void* ptr, size_t sz) {
        uint8_t* b = reinterpret_cast<uint8_t*>(ptr);
        std::memset(b + sz - 4, 0, 4);
        uint16_t crc = ComputeCrc(b, sz);
        uint16_t tick = 0x4321u;
        uint16_t crcBe = static_cast<uint16_t>((crc >> 8) | (crc << 8));
        std::memcpy(b + sz - 4, &tick, 2);
        std::memcpy(b + sz - 2, &crcBe, 2);
    };

    stampCrc(&hdr, sizeof(hdr));
    stampCrc(&em, sizeof(em));
    stampCrc(&gp, sizeof(gp));
    stampCrc(&mr, sizeof(mr));

    EncryptSection(raw.data(), &hdr, kOffsetHeader, sizeof(hdr), true, 13);
    EncryptSection(raw.data(), &em, kOffsetEmblem, sizeof(em), false, 5);
    EncryptSection(raw.data(), &gp, kOffsetGrandPrix, sizeof(gp), false, 19);
    EncryptSection(raw.data(), &mr, kOffsetMissionRun, sizeof(mr), false, 2);
}

int main()
{
    std::vector<uint8_t> raw;
    MakeSyntheticValidMkdsSave(raw);

    // 1. Load & verify initial stats
    MkdsSave save;
    std::string err;
    assert(save.Load(raw.data(), raw.size(), err));
    auto st0 = save.GetStats();
    assert(st0.nickname == "Yuji");
    assert(st0.hasEmblem);
    assert(st0.unlockedChars == 8);
    assert(st0.kartTier == 0);
    assert(!st0.allCupsMirror);
    assert(st0.goldCups == 0);
    assert(st0.beatenMissions == 0);

    // 2. Unlock 100% and save back into raw buffer
    save.UnlockEverything100();
    assert(save.IsDirty());
    assert(save.SaveInto(raw.data(), raw.size(), 11));

    // 3. Reload from re-encrypted raw buffer and verify every section CRC + unlock state!
    MkdsSave reloaded;
    assert(reloaded.Load(raw.data(), raw.size(), err));
    auto st1 = reloaded.GetStats();
    assert(st1.nickname == "Yuji");
    assert(st1.hasEmblem);
    assert(reloaded.GetEmblemData()[0] == 0x55); // Emblem preserved untouched!
    assert(st1.unlockedChars == 12);
    assert(st1.kartTier == 3);
    assert(st1.allCupsMirror);
    assert(st1.goldCups == 32);
    assert(st1.threeStarCups == 32);
    assert(st1.beatenMissions == 63);

    // 4. Verify ValueSearch 16-bit and 32-bit
    std::vector<uint8_t> demo(64, 0);
    assert(editors::ValueSearch::WriteAt(demo, 12, 99999u, true));
    auto matches = editors::ValueSearch::Find(demo, 99999u, true);
    assert(matches.size() == 1 && matches[0].offset == 12);

    std::printf("ALL DS Y Checkpoint unit tests PASSED (MKDS crypto/CRC/unlocks + ValueSearch)!\n");
    return 0;
}
