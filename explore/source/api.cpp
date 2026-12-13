#include "explore/explore.hpp"

namespace Explore {
	API& API::Log(LogLevel log_level, const std::string& message, std::source_location location) {
		Explore::Log(mState, log_level, message, location);	
		return *this;
	}
}

