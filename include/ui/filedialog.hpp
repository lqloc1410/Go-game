#pragma once
#include <optional>
#include <string>

bool fileDialogAvailable();
std::optional<std::string> pickOpenFile(void* ownerWindow, const std::string& initialDir);
std::optional<std::string> pickSaveFile(void* ownerWindow, const std::string& initialDir, const std::string& defaultName);
