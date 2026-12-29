#include "runtime_update_install.h"

#include "runtime_game_setup.h"
#include "runtime_language_install.h"
#include "runtime_single_instance.h"
#include <toml++/toml.hpp>
#include <vendor/json.hpp>

#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

// The public tree already ships stb. Only use its bounded raw DEFLATE decoder.
#define STBI_SUPPORT_ZLIB
#define STBI_ONLY_ZLIB
#define STBI_NO_STDIO
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

namespace darkness::update_check {
namespace {
namespace fs = std::filesystem;
using Phase = Installation::Phase;
using Bytes = std::vector<uint8_t>;
constexpr size_t kMaxArchive = 384u << 20;
constexpr char kLauncher[] = "TheDarknessSettings.exe";
constexpr char kManifest[] = "TheDarkness.package.toml";

void Require(bool ok, const std::string& message = "Invalid Windows update package.") {
    if (!ok) throw std::runtime_error(message);
}

struct Asset {
    std::wstring url;
    std::string hash;
    size_t size;
};

// Trust only a published asset of this project. Never take a download URL,
// executable name or destination path from the release description.
Asset Resolve(const Release& release, const std::string& current) {
    const auto target = ParseVersion(release.version), installed = ParseVersion(current);
    Require(target && installed && *target > *installed &&
            release.version.find_first_not_of("0123456789.") == std::string::npos &&
            release.tag == "v" + release.version, "Unexpected update version.");
    const std::string file = "Estacado-" + release.version + "-windows-x64.zip";
    const std::wstring tag(release.tag.begin(), release.tag.end());
    std::string body, error;
    if (!FetchText(L"https://api.github.com/repos/invinceble55-wq/Estacado-The-Darkness-Recomp/releases/tags/" +
                   tag, body, 4u << 20, error)) throw std::runtime_error(error);
    const auto info = nlohmann::json::parse(body);
    Require(info.at("tag_name") == release.tag && info.at("draft") == false);
    for (const auto& asset : info.at("assets")) {
        if (asset.at("name") != file || asset.at("state") != "uploaded") continue;
        const auto digest = asset.at("digest").get<std::string>();
        const size_t size = asset.at("size").get<size_t>();
        Require(size > 22 && size <= kMaxArchive && digest.size() == 71 &&
                digest.compare(0, 7, "sha256:") == 0 &&
                digest.find_first_not_of("0123456789abcdef", 7) == std::string::npos,
                "Missing or invalid Windows download checksum.");
        return {L"https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/releases/download/" +
                tag + L"/" + std::wstring(file.begin(), file.end()), digest.substr(7), size};
    }
    throw std::runtime_error("The Windows download is not available yet. Try again later.");
}

// Exact player distribution paths. No user settings, imported content, mods,
// saves, photos, or arbitrary new paths. Review when the packaging layout changes.
const std::set<std::string> kPackageFiles = {
    "CHANGELOG.md",
    "README.md",
    "TheDarkness.exe",
    "TheDarkness.mods.example.toml",
    "TheDarkness.package.toml",
    "TheDarkness.pc.example.toml",
    "TheDarknessSettings.exe",
    "amd_fidelityfx_dx12.dll",
    "languages/ru.toml",
    "libxess.dll",
    "licenses/AMD_FidelityFX_SDK_LICENSE.txt",
    "licenses/DearImGui_MIT.txt",
    "licenses/FFmpeg_LGPL-2.1.txt",
    "licenses/FFmpeg_LICENSE.md",
    "licenses/Intel_XeSS_SDK_LICENSE.txt",
    "licenses/Intel_XeSS_third-party-programs.txt",
    "licenses/LICENSE.txt",
    "licenses/NVIDIA_DLSSG_LICENSE.txt",
    "licenses/NVIDIA_DLSS_END_USER_TERMS.txt",
    "licenses/NVIDIA_DLSS_SDK_LICENSE.txt",
    "licenses/NVIDIA_REFLEX_LICENSE.txt",
    "licenses/ReXGlue_and_Xenia_BSD-3-Clause.txt",
    "licenses/SDL3_zlib.txt",
    "licenses/SIMDe_MIT.txt",
    "licenses/SMAA_MIT.txt",
    "licenses/Snappy_BSD-3-Clause.txt",
    "licenses/Streamline_MIT.txt",
    "licenses/Streamline_third_party.md",
    "licenses/THIRD_PARTY_NOTICES.md",
    "licenses/XenonRecomp_MIT.txt",
    "licenses/fmt_MIT.txt",
    "licenses/libmspack_LGPL-2.1.txt",
    "licenses/o1heap_MIT.txt",
    "licenses/spdlog_MIT.txt",
    "licenses/tomlplusplus_MIT.txt",
    "licenses/utfcpp_BSL-1.0.txt",
    "licenses/xxHash_BSD-2-Clause.txt",
    "mspack_lzx.dll",
    "nvngx_dlss.dll",
    "nvngx_dlssg.dll",
    "presets/balanced_1080p.toml",
    "presets/enhanced.toml",
    "presets/low_power_720p.toml",
    "presets/native_desktop_original.toml",
    "presets/original.toml",
    "presets/original_720p.toml",
    "presets/performance.toml",
    "presets/performance_1080p_fxaa.toml",
    "presets/quality_1440p.toml",
    "presets/quality_4k.toml",
    "presets/steam_deck_800p_compatibility.toml",
    "presets/validation_1440p_internal_2x.toml",
    "presets/validation_4k_windowed_internal_2x.toml",
    "rexgpu-xenos.dll",
    "rexruntime.dll",
    "runtime_data/pipeline_seed/545407EE.rtv.d3d12.xpso",
    "runtime_data/pipeline_seed/545407EE.xshi",
    "runtime_data/pipeline_seed/545407EE.xshp",
    "sl.common.dll",
    "sl.dlss_g.dll",
    "sl.interposer.dll",
    "sl.pcl.dll",
    "sl.reflex.dll",
};

std::string UpperHash(std::string hash) {
    for (char& c : hash) if (c >= 'a' && c <= 'f') c -= 'a' - 'A';
    return hash;
}

using Contents = std::map<std::string, std::string>;

Contents Unpack(const fs::path& archive, const Asset& asset, const fs::path& stage,
                const std::string& version, Installation& job) {
    Require(asset.size >= 22 && asset.size <= kMaxArchive && fs::file_size(archive) == asset.size);
    Bytes zip(asset.size);
    std::ifstream input(archive, std::ios::binary);
    Require(bool(input.read(reinterpret_cast<char*>(zip.data()), zip.size())));
    Require(game_setup::BytesSha256(zip.data(), zip.size()) == asset.hash,
            "Update checksum mismatch. No files were installed.");

    // Classic single-disk ZIP, no comments or ZIP64. The whole archive has
    // been authenticated before parsing. Use central lengths for data descriptors.
    auto word = [&](size_t p) -> uint32_t {
        Require(p + 2 <= zip.size());
        return zip[p] | (uint32_t(zip[p + 1]) << 8);
    };
    auto dword = [&](size_t p) { return word(p) | (word(p + 2) << 16); };
    const size_t end = zip.size() - 22;
    Require(dword(end) == 0x06054b50 && !dword(end + 4) && !word(end + 20));
    size_t p = dword(end + 16);
    Require(p + dword(end + 12) == end && word(end + 8) == word(end + 10));
    const size_t central = p;
    size_t total = 0;
    Contents files;
    for (uint32_t i = 0; i < word(end + 10); ++i) {
        Require(!job.cancel, "Update cancelled.");
        Require(p + 46 <= end && dword(p) == 0x02014b50 && !(word(p + 8) & 1));
        const auto method = word(p + 10);
        const size_t packed = dword(p + 20), size = dword(p + 24);
        const size_t length = word(p + 28), local = dword(p + 42);
        Require(length && p + 46 + length <= end);
        std::string name(reinterpret_cast<const char*>(zip.data() + p + 46), length);
        p += 46 + length + word(p + 30) + word(p + 32);
        std::replace(name.begin(), name.end(), '\\', '/');
        if (name.back() == '/' && !size) continue;  // Never create archive directories.
        Require(kPackageFiles.count(name) && !files.count(name),
                "Unrecognized package layout. Please install this version manually.");
        Require(local + 30 <= central && dword(local) == 0x04034b50 && word(local + 8) == method);
        const size_t offset = local + 30 + word(local + 26) + word(local + 28);
        total += size;
        Require(offset + packed <= central && size && size <= (256u << 20) &&
                total <= (768u << 20));
        Bytes bytes(size);
        if (method == 0 && size == packed) {
            std::copy_n(zip.data() + offset, size, bytes.data());
        } else {
            Require(method == 8 && stbi_zlib_decode_noheader_buffer(
                reinterpret_cast<char*>(bytes.data()), int(size),
                reinterpret_cast<const char*>(zip.data() + offset), int(packed)) == int(size));
        }
        const auto path = stage / name;
        fs::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        output.close();
        Require(bool(output), "Unable to stage the update. Check free space and folder permissions.");
        files.emplace(name, game_setup::BytesSha256(bytes.data(), bytes.size()));
    }
    Require(p == end && files.size() == kPackageFiles.size());
    const auto manifest = toml::parse_file((stage / kManifest).u8string());
    Require(manifest["package_version"].value_or(std::string{}) == version);
    const auto* entries = manifest["file"].as_array();
    Require(entries != nullptr);
    std::set<std::string> verified;
    for (const auto& entry : *entries) {
        const auto* row = entry.as_table();
        Require(row != nullptr);
        const auto name = (*row)["path"].value_or(std::string{});
        Require(files.count(name) && UpperHash(files.at(name)) ==
                (*row)["sha256"].value_or(std::string{}));
        verified.insert(name);
    }
    for (auto name : {kLauncher, "TheDarkness.exe", "rexgpu-xenos.dll", "rexruntime.dll"})
        Require(verified.count(name));
    return files;
}

bool Restart(const fs::path& root, const fs::path& work) {
    std::wstring command = L"\"" + (root / kLauncher).wstring() + L"\" --updated=" +
        work.filename().wstring().substr(std::wstring(L".estacado-update-").size());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW((root / kLauncher).c_str(), command.data(), nullptr, nullptr, FALSE,
                        0, nullptr, root.c_str(), &startup, &process)) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

void CheckPath(const fs::path& path, bool directory) {
    const DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        const auto code = GetLastError();
        Require(code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND,
                "Cannot access the installation folder.");
        return;
    }
    Require(!(attr & FILE_ATTRIBUTE_REPARSE_POINT) &&
            bool(attr & FILE_ATTRIBUTE_DIRECTORY) == directory,
            "A package path is redirected or has an unexpected type.");
}

struct Change {
    fs::path target, source, backup;
    bool saved = false, replaced = false;
};

void Apply(const fs::path& root, const fs::path& work, const Contents& files,
           Installation& job, bool& retain, bool (*restart)(const fs::path&, const fs::path&)) {
    RuntimeSingleInstance lock(kRuntimeTitleLockName);
    Require(lock.acquired(), "Close the game before updating.");
    std::vector<Change> changes;
    CheckPath(root, true);
    for (const auto& [name, hash] : files) {
        Require(!job.cancel, "Update cancelled.");
        const fs::path path = root / name;
        for (auto dir = path.parent_path(); dir != root; dir = dir.parent_path())
            CheckPath(dir, true);
        CheckPath(path, false);
        const auto source = work / "new" / name;
        Require(!hash.empty() && game_setup::FileSha256(source) == hash,
                "Staged update verification failed.");
        fs::create_directories(path.parent_path());
        fs::create_directories((work / "old" / name).parent_path());
        changes.push_back({path, source, work / "old" / name});
    }
    Require(!job.cancel, "Update cancelled.");
    job.phase = Phase::Installing;
    try {
        // All moves stay on the installation volume. Windows permits a running
        // image to be renamed; if this installation forbids it, roll back.
        for (auto& file : changes) {
            if (fs::exists(file.target)) {
                fs::rename(file.target, file.backup);
                file.saved = true;
            }
            fs::rename(file.source, file.target);
            file.replaced = true;
        }
        Require(restart(root, work), "Could not restart the launcher.");
    } catch (...) {
        for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
            std::error_code ec;
            if (it->replaced) fs::rename(it->target, it->source, ec);
            if (it->saved && !ec) fs::rename(it->backup, it->target, ec);
            if (ec) retain = true;
        }
        if (retain) throw std::runtime_error("Recovery incomplete. Previous files are in " +
                                            (work / "old").u8string());
        throw std::runtime_error("Update rolled back. Close other copies and check folder permissions.");
    }
}

void Install(const fs::path& root, const std::string& current, const Release& release,
             Installation& job) {
    Require(!RuntimeSingleInstance::Exists(kRuntimeTitleLockName), "Close the game before updating.");
    const Asset asset = Resolve(release, current);
    const auto work = root / (".estacado-update-" + std::to_string(GetCurrentProcessId()) +
                              "-" + std::to_string(GetTickCount64()));
    CheckPath(root, true);
    Require(fs::create_directory(work), "Cannot create the update folder.");
    bool retain = false;
    std::error_code ignored;
    try {
        const auto archive = work / "download.zip";
        job.phase = Phase::Downloading;
        std::string error;
        auto progress = [&](uint64_t received, uint64_t) {
            job.percent = int(received * 100 / asset.size);
            return !job.cancel && received <= asset.size;
        };
        if (!language_install::DownloadFile(asset.url, archive, asset.hash, progress, error))
            throw std::runtime_error(error);
        job.phase = Phase::Verifying;
        auto files = Unpack(archive, asset, work / "new", release.version, job);
        Apply(root, work, files, job, retain, Restart);
    } catch (...) {
        if (!retain) fs::remove_all(work, ignored);
        throw;
    }
    // The OS may keep the old launcher mapped until this process exits.
    fs::remove_all(work, ignored);
}
}  // namespace

// The old launcher can remain mapped while its process exits. Restrict
// cleanup to that one filename under our own PID/tick directory.
void FinishRestart(const fs::path& root, const std::wstring& args) {
    const std::wstring prefix = L"--updated=";
    if (args.compare(0, prefix.size(), prefix) != 0) return;
    const auto id = args.substr(prefix.size());
    const auto dash = id.find(L'-');
    if (dash == std::wstring::npos || !dash || dash > 10 || id.size() <= dash + 1 ||
        id.size() > 31 || id.find_last_of(L'-') != dash ||
        id.find_first_not_of(L"0123456789-") != std::wstring::npos) return;
    const auto work = root / (L".estacado-update-" + id);
    const auto old = work / "old";
    HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, wcstoul(id.c_str(), nullptr, 10));
    if (parent) {
        const auto status = WaitForSingleObject(parent, 5000);
        CloseHandle(parent);
        if (status != WAIT_OBJECT_0) return;
    }
    try {
        CheckPath(work, true);
        CheckPath(old, true);
        CheckPath(old / kLauncher, false);
        DeleteFileW((old / kLauncher).c_str());
        RemoveDirectoryW(old.c_str());
        RemoveDirectoryW(work.c_str());
    } catch (...) {
        // Never follow a junction or interrupt startup for leftover files.
    }
}

void Installation::Start(fs::path root, std::string current, Release release) {
    worker = std::thread([this, root, current, release] {
        try {
            Install(root, current, release, *this);
            phase = Phase::Restarted;
        } catch (const std::exception& ex) {
            error = ex.what();
            phase = Phase::Failed;
        }
    });
}

}  // namespace darkness::update_check
