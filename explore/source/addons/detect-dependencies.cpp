#include "explore/addons.hpp"
#include "explore/logger.hpp"

namespace Explore {
	namespace fs = std::filesystem;

	std::vector<fs::path> DetectAddons(const char* addon) {
		std::vector<fs::path> retval = {};
		const auto addons = fs::path(std::format("{}s/", addon));

		// TODO: Handle addon different than "simulation" or "plugin"
		// TODO: Handle when path doesn't exist
		// TODO: Handle when path is not a directory
		// TODO: Handle insufficient permissions

		for (auto addon_directory: fs::directory_iterator(addons)) {
			if (not fs::is_directory(addon_directory)) {
				continue;
			}

			const auto addon_path = addon_directory.path();
			const auto addon_source = addon_path / std::format("{}.cpp", addon);
			if (not fs::exists(addon_source)) {
				// TODO: Log WARNING
				continue;
			}

			const auto cmake_path = addon_path / "CMakeLists.txt";
			if (not fs::exists(cmake_path)) {
				// TODO: Log WARNING
				continue;
			}

			retval.push_back(addon_path);
		}
		return retval;
	}
}
