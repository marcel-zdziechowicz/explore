#include <filesystem>
#include <unordered_map>
#include <optional>
#include <string_view>
#include <string>

#include <clang-c/CXString.h>
#include <clang-c/Index.h>

#include "explore/state.hpp"
#include "explore/logger.hpp"

namespace Explore::Simulations {
	struct FieldInfo {
		std::string name;
		std::string type;
		std::size_t offset;
		std::size_t size;
		std::size_t alignment;
		std::size_t stride;
		std::size_t count;
		bool is_array;
	};

	constexpr std::string_view LayoutError(long long code) {
    switch (code) {
			case CXTypeLayoutError_Invalid:          return "Invalid type";
			case CXTypeLayoutError_Incomplete:       return "Incomplete type";
			case CXTypeLayoutError_Dependent:        return "Dependent type";
			case CXTypeLayoutError_NotConstantSize:  return "Non-constant size";
			case CXTypeLayoutError_InvalidFieldName: return "Invalid field name";
			case CXTypeLayoutError_Undeduced:        return "Undeduced type";
			default:                                 return "Unknown error";
    }
	}
	
	inline std::optional<std::unordered_map<std::string, FieldInfo>>
	Analyze(State& state, const std::filesystem::path& index_file) {

		if (not std::filesystem::exists(index_file)) {
			Log(state, ERROR, std::format("Simulation file doesn't exist: {}", index_file));
			return std::nullopt;
		}
		
		CXIndex index = clang_createIndex(0, 0);	
		if (not index) {
			Log(state, ERROR, "Failed to create clang index");
			return std::nullopt;
		}

		const char* args[] = { "-x", "c++", "-std=c++26" };
		const std::size_t args_len = sizeof(args) / sizeof(args[0]);
		CXTranslationUnit unit = clang_parseTranslationUnit(
				index, index_file.c_str(), args, args_len, 
				nullptr, 0, CXTranslationUnit_None
		);

		if (not unit) {
			clang_disposeIndex(index);
			return std::nullopt;
		}

		CXCursor root = clang_getTranslationUnitCursor(unit);

		struct VisitorData {
			std::unordered_map<std::string, FieldInfo> fields;
			State& state;
			bool failed;
		};

		VisitorData visitor_data = {
			.fields = {},
			.state = state,
			.failed = false
		};

		clang_visitChildren(root, [](CXCursor cursor, CXCursor, CXClientData data) {
			if (not data) {
				return CXChildVisit_Break;
			}

			if (clang_getCursorKind(cursor) != CXCursor_StructDecl) {
				return CXChildVisit_Recurse;
			}

			const std::string_view struct_name = "ExploreSimulation_Data";
			CXString name = clang_getCursorSpelling(cursor);
			bool isCursorDefinition = clang_isCursorDefinition(cursor);
			if (clang_getCString(name) != struct_name || !isCursorDefinition) {
				clang_disposeString(name);
				return CXChildVisit_Continue;
			}

			clang_disposeString(name);

			clang_visitChildren(cursor, [](CXCursor field, CXCursor, CXClientData data) {
				if (not data) {
					return CXChildVisit_Break;
				}

				auto& visitor_data = *static_cast<VisitorData*>(data);

				if (clang_getCursorKind(field) != CXCursor_FieldDecl) {
					return CXChildVisit_Continue;
				}

				CXString name = clang_getCursorSpelling(field);
				CXType type = clang_getCursorType(field);
				CXString type_name = clang_getTypeSpelling(type);
				auto name_c_str = clang_getCString(name);

				auto offset = clang_Cursor_getOffsetOfField(field);
				if (offset < 0) {
					visitor_data.failed = true;
					auto error_sv = LayoutError(offset);
					auto log = std::format(
						"ExploreSimulation_Data '{}' field error: {}",
						name_c_str, error_sv
					);
					Log(visitor_data.state, ERROR, log);
				}

				auto size = clang_Type_getSizeOf(type);
				if (size < 0) {
					visitor_data.failed = true;
					auto error_sv = LayoutError(size);
					auto log = std::format(
						"ExploreSimulation_Data '{}' field error: {}",
						name_c_str, error_sv
					);
					Log(visitor_data.state, ERROR, log);
				}

				auto alignment = clang_Type_getAlignOf(type);
				if (alignment < 0) {
					visitor_data.failed = true;
					auto error_sv = LayoutError(alignment);
					auto log = std::format(
						"ExploreSimulation_Data '{}' field error: {}",
						name_c_str, error_sv
					);
					Log(visitor_data.state, ERROR, log);
				}

				auto stride = 0LL;
				auto count = 0LL;
				auto is_array = (type.kind == CXType_ConstantArray);

				if (is_array) {
					CXType element = clang_getArrayElementType(type);
					stride = clang_Type_getSizeOf(element);
					if (stride < 0) {
						visitor_data.failed = true;
						auto error_sv = LayoutError(stride);
						auto log = std::format(
							"ExploreSimulation_Data '{}' field error: {}",
							name_c_str, error_sv
						);
						Log(visitor_data.state, ERROR, log);
					}
					count = clang_getArraySize(type);
					if (count < 0) {
						visitor_data.failed = true;
						auto error_sv = LayoutError(count);
						auto log = std::format(
							"ExploreSimulation_Data '{}' field error: {}",
							name_c_str, error_sv
						);
						Log(visitor_data.state, ERROR, log);
					}
				}

				visitor_data.fields[name_c_str] = {
					.name = name_c_str,
					.type = clang_getCString(type_name),
					.offset = static_cast<size_t>(offset),
					.size = static_cast<size_t>(size),
					.alignment = static_cast<size_t>(alignment),
					.stride = static_cast<size_t>(stride),
					.count = static_cast<size_t>(count),
					.is_array = is_array
				};

				clang_disposeString(type_name);
				clang_disposeString(name);

				return CXChildVisit_Continue;
			}, data);

			return CXChildVisit_Break;
		}, &visitor_data);

		clang_disposeTranslationUnit(unit);
		clang_disposeIndex(index);

		if (visitor_data.failed) {
			return std::nullopt;
		}

		if (visitor_data.fields.empty()) {
			return std::nullopt;
		}

		return visitor_data.fields;
	}
}
