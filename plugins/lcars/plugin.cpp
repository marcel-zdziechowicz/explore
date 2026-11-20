#include <print>

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include <explore/plugin-api.hpp>

GLFWwindow* window = nullptr;

namespace {
	void APIENTRY GL_DebugCallback(GLenum /*source*/, GLenum type, GLuint id, GLenum severity,
		GLsizei /*length*/, const GLchar* message, const void* /*user*/) {
		if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
			return;
		}
		std::println(stderr, "[GL] type = {:#x} id = {} severity = {:#x}: {}",
			type, id, severity, message);
	}

	void GLFW_ErrorCallback(int code, const char* description) {
		std::println(stderr, "[GLFW] Error {}: {}", code, description);
	}

	void GLFW_KeyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
		if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
	}
}

namespace Explore::Plugins {

	extern "C"
	__attribute__((visibility("default")))
	void ExplorePlugin_Dependencies(std::vector<std::string_view>* dependencies) {
		(void)dependencies;
		// TODO:
		return;
	}


	extern "C"
	__attribute__((visibility("default")))
	bool ExplorePlugin_Init(API&, Plugin& plugin) {
		glfwSetErrorCallback(GLFW_ErrorCallback);
		if (!glfwInit()) {
			std::println(stderr, "Failed to initialize GLFW!");
			return false;
		}

		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
		glfwWindowHint(GLFW_SAMPLES, 4);
#ifndef NDEBUG
		glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif
		glfwWindowHint(GLFW_FLOATING, GLFW_TRUE); // Ignored on Wayland
		glfwWindowHintString(GLFW_WAYLAND_APP_ID, "explore");
		glfwWindowHintString(GLFW_X11_CLASS_NAME, "explore");
		glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "explore");

		window = glfwCreateWindow(720, 480, "Explore", nullptr, nullptr);
		if (window == nullptr) {
			std::println(stderr, "Failed to create a window / OpenGL 4.6 core context");
			glfwTerminate();
			return false;
		}

		glfwMakeContextCurrent(window);
		glfwSwapInterval(1); // vsync
		glfwSetKeyCallback(window, GLFW_KeyCallback);

		if (gladLoadGL(glfwGetProcAddress) == 0) {
			std::println(stderr, "Failed to load OpenGL functions (GLAD)");
			glfwDestroyWindow(window);
			glfwTerminate();
			return false;
		}

		std::println("OpenGL {} | GLSL {} | {}",
			reinterpret_cast<const char*>(glGetString(GL_VERSION)),
			reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)),
			reinterpret_cast<const char*>(glGetString(GL_RENDERER))
		);

		GLint context_flags = 0;
		glGetIntegerv(GL_CONTEXT_FLAGS, &context_flags);
		if (context_flags & GL_CONTEXT_FLAG_DEBUG_BIT) {
			glEnable(GL_DEBUG_OUTPUT);
			glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
			glDebugMessageCallback(GL_DebugCallback, nullptr);
		}

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGui::GetIO().IniFilename = nullptr; // bez imgui.ini obok binarki
		ImGui::StyleColorsDark();
		ImGui_ImplGlfw_InitForOpenGL(window, true);
		ImGui_ImplOpenGL3_Init("#version 460 core");

		plugin.name = "LCARS";
		plugin.description = "Legitimately Cool Administration and Rendering System";
		plugin.author = "Marcel 'zdzichu' Zdziechowicz";
		plugin.version = "1.0";
		plugin.StartFrame = Explore::Plugins::StartFrame;
		plugin.EndFrame = Explore::Plugins::EndFrame;
		plugin.Cleanup = Explore::Plugins::Cleanup;

		return true;
	}

	void StartFrame(API&) {
		glfwPollEvents();

		int fbWidth = 0;
		int fbHeight = 0;
		glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
		if (fbWidth == 0 || fbHeight == 0) {
			return;
		}

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		glViewport(0, 0, fbWidth, fbHeight);
	}

	void EndFrame(API&) {
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		glfwSwapBuffers(window);
	}

	void Cleanup(API&) {
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();

		glfwDestroyWindow(window);
		glfwTerminate();
	}

}

