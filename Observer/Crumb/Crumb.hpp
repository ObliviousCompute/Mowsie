#pragma once
#include "Relic/Inlay/Covet/Covet.hpp"
#include <filesystem>
#include <optional>
#include <chrono>
#include <memory>
#include <string_view>

namespace Mowsie {
struct Canvas;
struct TitleMenu;
enum class TitleResult {Active,Resume,Detach,Exit};
std::shared_ptr<TitleMenu> OpenTitle(const std::filesystem::path& root,std::string_view identity);
void RenderTitle(TitleMenu& title,Canvas& c,std::chrono::steady_clock::time_point now);
TitleResult InputTitle(TitleMenu& title,std::string_view bytes);
TitleResult TickTitle(TitleMenu& title);
struct CrumbSelection {
    std::optional<Relic::Crumb::Entropy> Entropy;
};
// Unlock or create the single local Crumb.
std::optional<CrumbSelection> SelectCrumb(const std::filesystem::path& root);
}
