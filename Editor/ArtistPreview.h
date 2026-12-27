#pragma once
#include "wiResourceManager.h"

wi::Resource ModelThumbnail(const std::string& path);

inline constexpr int PreviewSize = 128;
std::vector<uint8_t> DecodePreview(const std::string& path);
wi::Resource DDSPreview(const std::string& path);
