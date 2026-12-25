// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_update.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The signed firmware update without a board: which image uploaded from the panel may be set to boot, and how it is written into the other slot.
#include <cstdint>
#include <cstring>
#include <string>

#include "../core/ota_slot.hpp"
#include "../core/upload_sig.hpp"
#include "check.hpp"

namespace upload_sig = eh3d::upload_sig;
namespace release_sig = eh3d::release_sig;
namespace ed25519 = eh3d::ed25519;

namespace {
// A signature made by ssh-keygen -Y sign -n eh3d-release with a key made for the tests only (its public half below), over the message below.
const std::uint8_t kTestKey[32] = {0xb0, 0x8a, 0xb0, 0x24, 0x74, 0x4a, 0xbe, 0x21, 0x24, 0x78, 0xaa, 0x92, 0x6c, 0xe7, 0x77, 0x49,
                                   0xbb, 0x90, 0x6c, 0x57, 0x76, 0x27, 0x87, 0xf2, 0xe3, 0x59, 0x01, 0xdc, 0x85, 0xf5, 0x39, 0xc9};
const char* const kTestMessage = "EH3D node image for the test of the signature\n";
const char* const kTestSignature =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgsIqwJHRKviEkeKqSbOd3SbuQbF\n"
    "d2J4fy41kB3IX1OckAAAAMZWgzZC1yZWxlYXNlAAAAAAAAAAZzaGE1MTIAAABTAAAAC3Nz\n"
    "aC1lZDI1NTE5AAAAQFqGnIlGGzxTu6ZIDQq9hTtyfP2ZJYtwU6jFYoGaKmxh2ocQnvUmiJ\n"
    "tv1AyrbvjL8QcBZ233LGprMAe2T/sqLA4=\n"
    "-----END SSH SIGNATURE-----\n";

void hash_of(const std::string& text, std::uint8_t* out) { ed25519::sha512(reinterpret_cast<const std::uint8_t*>(text.data()), text.size(), out); }

struct FakeSlot {
    std::uint8_t data[64] = {};
    bool write(std::size_t offset, const std::uint8_t* bytes, std::size_t n) {
        if (offset + n > sizeof data) return false;
        std::memcpy(data + offset, bytes, n);
        return true;
    }
    bool erase_header() {
        std::memset(data, 0, 16);
        return true;
    }
};
}  // namespace

TEST(an_uploaded_image_needs_the_signature_of_the_release_key_over_its_bytes) {
    std::uint8_t sha512[64];
    hash_of(kTestMessage, sha512);
    CHECK(std::string(upload_sig::judge(false, kTestSignature, sha512, nullptr, kTestKey)).empty());
    CHECK(std::string(upload_sig::judge(false, "", sha512, nullptr, kTestKey)) == "upload_no_signature");
    CHECK(std::string(upload_sig::judge(false, kTestSignature, sha512, nullptr)) == "upload_signature_bad");   // the test key is not the release key
    hash_of(std::string(kTestMessage) + "x", sha512);
    CHECK(std::string(upload_sig::judge(false, kTestSignature, sha512, nullptr, kTestKey)) == "upload_signature_bad");
    CHECK(std::string(upload_sig::judge(false, "not a signature", sha512, nullptr, kTestKey)) == "upload_signature_bad");
}

TEST(only_a_newer_version_is_installed) {
    CHECK(std::string(upload_sig::judge_version(false, "0.0.9", "0.0.8")).empty());
    CHECK(std::string(upload_sig::judge_version(false, "0.0.8", "0.0.8")) == "not_newer");
    CHECK(std::string(upload_sig::judge_version(false, "0.0.7", "0.0.8")) == "not_newer");
    CHECK(std::string(upload_sig::judge_version(false, "junk", "0.0.8")) == "not_newer");
}

TEST(a_signature_waits_for_its_image_once_and_not_for_ever) {
    upload_sig::Pending pending;
    CHECK(!pending.put("", 0));
    CHECK(!pending.put(std::string(release_sig::kMaxSignatureText + 1, 'a'), 0));
    CHECK(pending.put(kTestSignature, 1000));
    CHECK(pending.take(1000 + upload_sig::kKeepMs) == kTestSignature);
    CHECK(pending.take(1000 + upload_sig::kKeepMs).empty());
    CHECK(pending.put(kTestSignature, 1000));
    CHECK(pending.take(1001 + upload_sig::kKeepMs).empty());
}

TEST(a_slot_cannot_be_started_until_the_image_is_accepted) {
    std::uint8_t image_bytes[48];
    for (std::size_t i = 0; i < sizeof image_bytes; ++i) image_bytes[i] = static_cast<std::uint8_t>(i + 1);
    FakeSlot refused;
    {
        eh3d::ota::SlotImage<FakeSlot> image(refused);
        CHECK(image.write(image_bytes, sizeof image_bytes));
        CHECK(refused.data[0] == 0);   // the first bytes are held back
    }
    CHECK(refused.data[0] == 0);
    FakeSlot late;
    {
        eh3d::ota::SlotImage<FakeSlot> image(late);
        CHECK(image.write(image_bytes, sizeof image_bytes));
        CHECK(image.commit());
    }
    CHECK(late.data[0] == 0);   // committed, then refused by a later check: the first bytes are erased again
    FakeSlot accepted;
    {
        eh3d::ota::SlotImage<FakeSlot> image(accepted);
        CHECK(image.write(image_bytes, 7));
        CHECK(image.write(image_bytes + 7, sizeof image_bytes - 7));
        CHECK(image.commit());
        image.keep();
    }
    CHECK(std::memcmp(accepted.data, image_bytes, sizeof image_bytes) == 0);
}

int main() { return check::run_all("update"); }
