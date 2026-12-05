#include "explore/engine-api.hpp"

namespace Explore {
	void API::Log(LogLevel log_level, const std::string& message, std::source_location location) {
		Explore::Log(mState, log_level, message, location);	
	}
}

