#pragma once

#include <string>

namespace saga::mod {

struct ExecutableCheck {
    bool compatible;
    std::wstring details;
};

ExecutableCheck check_host_executable(const std::wstring &manifest_path);

}
