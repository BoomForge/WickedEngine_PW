#pragma once
#include "wiArchive.h"
#include <filesystem>
#include <fstream>

namespace pixelwolf
{
	// Keep the destination directory for relative asset paths. Archive normally writes
	// on destruction without reporting failure, so take ownership of the bytes here.
	inline bool SaveSceneArchive(wi::Archive& archive, const std::string& filename)
	{
		wi::vector<uint8_t> bytes;
		archive.WriteData(bytes);
		archive = wi::Archive();

		namespace fs = std::filesystem;
		std::error_code ec;
		const fs::path temp = filename + ".pixelwolf.tmp";
		if (fs::exists(temp, ec) || ec)
			return false;
		std::ofstream stream(temp, std::ios::binary);
		if (!stream)
			return false;
		stream.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
		stream.close();
		if (stream)
		{
			fs::rename(temp, filename, ec);
			if (!ec)
				return true;
		}
		fs::remove(temp, ec);
		return false;
	}
}
