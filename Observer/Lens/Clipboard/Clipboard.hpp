#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace Mowsie::Clipboard {
// Linux desktop clipboard: text goes through stdin/stdout, never a command argument.
// Use the optional desktop companion, then installed wl-clipboard, xclip or xsel.
bool Copy(std::string_view text);
// Public data only. OSC 52 is best effort, never a confirmed clipboard write.
bool CopyPublic(std::string_view text,bool preferDesktop=true);
bool Desktop();
std::optional<std::string> Paste();
}
