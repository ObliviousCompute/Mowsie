#pragma once
#include <filesystem>

namespace Relic {
std::filesystem::path ProfileHome();
void CheckInvokePath(const std::filesystem::path& file,bool creating);
}
