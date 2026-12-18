#include "executable_check.h"

#include <windows.h>
#include <bcrypt.h>
#include <winnt.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace saga::mod {
namespace {

bool read_manifest_value(const std::wstring &path, const wchar_t *key,
                         std::wstring *value) {
    wchar_t buffer[256];
    DWORD length = GetPrivateProfileStringW(L"executable", key, L"", buffer,
                                            static_cast<DWORD>(std::size(buffer)),
                                            path.c_str());
    if (length == 0 || length >= std::size(buffer)) {
        return false;
    }
    *value = buffer;
    return true;
}

bool parse_hex(const std::wstring &value, std::uint32_t *parsed) {
    if (value.empty()) {
        return false;
    }
    wchar_t *end = nullptr;
    unsigned long number = wcstoul(value.c_str(), &end, 16);
    if (end == value.c_str() || *end != L'\0' || number > 0xffffffffUL) {
        return false;
    }
    *parsed = static_cast<std::uint32_t>(number);
    return true;
}

bool sha256_file(const std::wstring &path, std::wstring *hex_digest) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD object_size = 0;
    DWORD digest_size = 0;
    DWORD result_size = 0;
    std::vector<UCHAR> hash_object;
    std::array<UCHAR, 32> digest{};
    bool success = false;

    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                    0) != 0) {
        return false;
    }
    if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
                          reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size),
                          &result_size, 0) != 0 ||
        BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH,
                          reinterpret_cast<PUCHAR>(&digest_size), sizeof(digest_size),
                          &result_size, 0) != 0 ||
        digest_size != digest.size()) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return false;
    }

    hash_object.resize(object_size);
    if (BCryptCreateHash(algorithm, &hash, hash_object.data(), object_size, nullptr,
                         0, 0) != 0) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return false;
    }

    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        std::array<UCHAR, 64 * 1024> buffer{};
        success = true;
        for (;;) {
            DWORD bytes_read = 0;
            if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()),
                          &bytes_read, nullptr)) {
                success = false;
                break;
            }
            if (bytes_read == 0) {
                break;
            }
            if (BCryptHashData(hash, buffer.data(), bytes_read, 0) != 0) {
                success = false;
                break;
            }
        }
        CloseHandle(file);
    }

    if (success && BCryptFinishHash(hash, digest.data(), digest_size, 0) == 0) {
        std::wostringstream output;
        output << std::hex << std::setfill(L'0');
        for (UCHAR byte : digest) {
            output << std::setw(2) << static_cast<unsigned int>(byte);
        }
        *hex_digest = output.str();
    } else {
        success = false;
    }

    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return success;
}

std::wstring lower(std::wstring value) {
    for (wchar_t &character : value) {
        character = static_cast<wchar_t>(std::towlower(character));
    }
    return value;
}

}

ExecutableCheck check_host_executable(const std::wstring &manifest_path) {
    std::wstring expected_machine_text;
    std::wstring expected_base_text;
    std::wstring expected_size_text;
    std::wstring expected_hash;
    if (!read_manifest_value(manifest_path, L"machine", &expected_machine_text) ||
        !read_manifest_value(manifest_path, L"image_base", &expected_base_text) ||
        !read_manifest_value(manifest_path, L"image_size", &expected_size_text) ||
        !read_manifest_value(manifest_path, L"sha256", &expected_hash)) {
        return {false, L"binding manifest is missing or incomplete"};
    }

    std::uint32_t expected_machine = 0;
    std::uint32_t expected_base = 0;
    std::uint32_t expected_size = 0;
    if (!parse_hex(expected_machine_text, &expected_machine) ||
        !parse_hex(expected_base_text, &expected_base) ||
        !parse_hex(expected_size_text, &expected_size) || expected_size == 0 ||
        expected_hash.size() != 64 ||
        lower(expected_hash) == L"replace_with_64_hex_digits") {
        return {false, L"binding manifest has placeholder or invalid values"};
    }

    wchar_t executable_path[MAX_PATH];
    DWORD path_length = GetModuleFileNameW(nullptr, executable_path, MAX_PATH);
    if (path_length == 0 || path_length >= MAX_PATH) {
        return {false, L"could not resolve the host executable path"};
    }

    HMODULE executable = GetModuleHandleW(nullptr);
    auto *dos_header = reinterpret_cast<const IMAGE_DOS_HEADER *>(executable);
    if (dos_header->e_magic != IMAGE_DOS_SIGNATURE || dos_header->e_lfanew <= 0) {
        return {false, L"host executable has an invalid DOS header"};
    }
    auto *nt_headers = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(
        reinterpret_cast<const BYTE *>(executable) + dos_header->e_lfanew);
    if (nt_headers->Signature != IMAGE_NT_SIGNATURE ||
        nt_headers->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        nt_headers->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        return {false, L"host executable is not a valid 32-bit x86 PE image"};
    }

    std::uint32_t image_base = nt_headers->OptionalHeader.ImageBase;
    std::uint32_t image_size = nt_headers->OptionalHeader.SizeOfImage;
    if (expected_machine != nt_headers->FileHeader.Machine ||
        expected_base != image_base || expected_size != image_size) {
        return {false, L"host executable PE layout does not match the binding manifest"};
    }

    std::wstring actual_hash;
    if (!sha256_file(executable_path, &actual_hash)) {
        return {false, L"could not calculate the host executable SHA-256"};
    }
    if (lower(expected_hash) != actual_hash) {
        return {false, L"host executable SHA-256 does not match the binding manifest"};
    }

    return {true, L"host executable matches the local binding manifest"};
}

}
