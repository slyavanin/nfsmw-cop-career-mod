#include "career/police_fleet.hpp"
#include "career/police_profile_codec.hpp"
#include "career/police_profile_archive.hpp"
#include "game/settings.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace cpa;
using namespace cpa::career;
using namespace cpa::career::archive;
static void Check(bool ok, int line)
{
    if (!ok) { std::fprintf(stderr, "Fleet test failed: %d\n", line); std::exit(1); }
}
#define CHECK(value) Check((value), __LINE__)

static void TestCodec()
{
    CPoliceCareerProfile::SState input;
    input.nExperience = 123456;
    input.nSelectedServiceCar = 41;
    input.nSelectedRacerCar = 17;
    input.vehicleArrests[0] = {41, 12};
    input.knownFleetModels[0] = {0x12345678, 8};
    input.knownFleetModels[1] = {0xABCDEF01, 0};
    PoliceProfileCodec::Buffer bytes;
    CHECK(PoliceProfileCodec::Encode(42, 10000, input, bytes));
    CPoliceCareerProfile::SState output;
    const char* migration = nullptr;
    CHECK(PoliceProfileCodec::Decode(bytes.data(), bytes.size(), 42, 10000, output, migration));
    CHECK(output.nSelectedServiceCar == 41 && output.nSelectedRacerCar == 17);
    CHECK(output.nExperience == input.nExperience && output.vehicleArrests[0].count == 12);
    CHECK(output.knownFleetModels[0].key == 0x12345678 && output.knownFleetModels[0].slot == 8);
    CHECK(output.knownFleetModels[1].key == 0xABCDEF01);
    bytes.back() ^= 1;
    CHECK(!PoliceProfileCodec::Decode(bytes.data(), bytes.size(), 42, 10000, output, migration));
    CHECK(output.nSelectedServiceCar == 41);
    bytes.back() ^= 1;

    // Every nested historical schema retains its own exact size/checksum.
    const std::size_t sizes[] = {sizeof(SSidecarFile), sizeof(SSidecarFile), sizeof(SPhoneSidecarFile),
        sizeof(SVehicleSidecarFile), sizeof(SExperienceSidecarFile), sizeof(SModelFleetSidecarFile),
        sizeof(SMilestoneSidecarFile), sizeof(SCaseExperienceSidecarFile), sizeof(SQuickArrestsSidecarFile)};
    for (std::uint16_t version = 3; version <= 11; ++version)
    {
        const auto size = static_cast<std::uint16_t>(sizes[version - 3]);
        std::vector<std::uint8_t> old(bytes.begin(), bytes.begin() + size);
        std::memcpy(old.data() + 4, &version, 2);
        std::memcpy(old.data() + 6, &size, 2);
        std::memset(old.data() + size - 4, 0, 4);
        const auto checksum = PoliceProfileCodec::CalculateChecksum(old.data(), old.size());
        std::memcpy(old.data() + size - 4, &checksum, 4);
        CHECK(PoliceProfileCodec::Decode(old.data(), old.size(), 42, 10000, output, migration));
        CHECK(output.nSelectedServiceCar == 41 && output.vehicleArrests[0].count == (version >= 6 ? 12u : 0u));
        CHECK(output.knownFleetModels[0].key == 0);
    }
    // Even a valid checksum must not admit a duplicate model or an invalid slot.
    input.knownFleetModels[1] = input.knownFleetModels[0];
    CHECK(PoliceProfileCodec::Encode(42, 10000, input, bytes));
    CHECK(!PoliceProfileCodec::Decode(bytes.data(), bytes.size(), 42, 10000, output, migration));
    input.knownFleetModels[1] = {0xABCDEF01, 10};
    CHECK(PoliceProfileCodec::Encode(42, 10000, input, bytes));
    CHECK(!PoliceProfileCodec::Decode(bytes.data(), bytes.size(), 42, 10000, output, migration));
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "custom";
    char temp[MAX_PATH]{}, directory[MAX_PATH]{};
    CHECK(GetTempPathA(MAX_PATH, temp));
    CHECK(GetTempFileNameA(temp, "cpf", 0, directory));
    CHECK(DeleteFileA(directory));
    CHECK(CreateDirectoryA(directory, nullptr));
    CHECK(SetCurrentDirectoryA(directory));
    CHECK(CreateDirectoryA("SCRIPTS", nullptr));
    CHECK(CreateDirectoryA("SCRIPTS/CopPlayerAlly", nullptr));
    CHECK(CreateDirectoryA("SCRIPTS/CopPlayerAlly/Config", nullptr));
    CHECK(CreateDirectoryA("SCRIPTS/CopPlayerAlly/Config/PoliceCareer", nullptr));
    const char* file = "SCRIPTS/CopPlayerAlly/Config/PoliceCareer/Fleet.ini";
    std::ofstream ini(file);
    CHECK(ini.good());
    if (mode == "legacy") ini << "[Vehicle1]\nModel = COPMIDSIZE\n";
    else
    {
        ini << "[Fleet]\nActivePreset = " << (mode == "unknown" ? "Unknown" : "CityPatrol") << "\n";
        ini << "[Vehicle1]\nRank = Rank1\nModel.Stock = cs_viper_copmidsize\n";
        if (mode != "starter") ini << "Model.CityPatrol = cs_viper_copmidsize\n";
        ini << "[Vehicle2]\nModel.CityPatrol = " << (mode == "empty" ? "" : "cs_gto_copgto") << "\n";
        ini << "[Vehicle9]\nModel.CityPatrol = None\nModel.Stock = None\n";
    }
    ini.close();
    SettingsLoader::InitializePoliceCareerBalanceOnce();
    const bool valid = mode == "custom" || mode == "legacy";
    CHECK(PoliceFleetProgression::IsConfigured() == valid);
    if (mode == "custom")
    {
        CHECK(PoliceFleetProgression::GetPresets().size() == 2);
        CHECK(PoliceFleetProgression::GetAvailableVehicleMask() == 3);
        CHECK(PoliceFleetProgression::GetAvailableVehicleCount() == 2);
        CHECK(PoliceFleetProgression::GetUnlockedVehicleMask(16) == 1);
        CHECK(PoliceFleetProgression::GetUnlockedVehicleMask(1) == 3);
        CHECK(!PoliceFleetProgression::GetVehicles()[8].modelName[0]);
    }
    if (mode == "legacy") CHECK(std::strcmp(PoliceFleetProgression::GetVehicles()[0].modelName, "COPMIDSIZE") == 0);
    CHECK(PoliceFleetProgression::Configure(PoliceFleetProgression::GetDefaultConfiguration()));
    CHECK(PoliceFleetProgression::GetAvailableVehicleCount() == 4);
    auto config = PoliceFleetProgression::GetDefaultConfiguration();
    config.activePreset = "RockportFinest";
    CHECK(PoliceFleetProgression::Configure(config));
    CHECK(PoliceFleetProgression::GetAvailableVehicleCount() == 9);
    config.presets[1].models[8] = config.presets[0].models[1];
    CHECK(!PoliceFleetProgression::Configure(config));
    CHECK(PoliceFleetProgression::Configure(PoliceFleetProgression::GetDefaultConfiguration()));
    TestCodec();
    CHECK(DeleteFileA(file));
    RemoveDirectoryA("SCRIPTS/CopPlayerAlly/Config/PoliceCareer");
    RemoveDirectoryA("SCRIPTS/CopPlayerAlly/Config");
    RemoveDirectoryA("SCRIPTS/CopPlayerAlly");
    RemoveDirectoryA("SCRIPTS");
    SetCurrentDirectoryA(temp);
    RemoveDirectoryA(directory);
    std::printf("Fleet presets and sidecar checks passed (%s)\n", mode.c_str());
}
