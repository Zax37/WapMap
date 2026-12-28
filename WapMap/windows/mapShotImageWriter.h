#pragma once
#include <rgbaImage.h>
#include <filesystem>
namespace MapShotImageWriter {
int JpegQuality(int compression);
bool Save(const RgbaImage& image, const std::filesystem::path& path, int option);
}
