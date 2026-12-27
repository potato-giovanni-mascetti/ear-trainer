#include <string>
#include <array>
#include <stdio.h>
#include <filesystem>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include "audio/AudioManager.h"

#include <spdlog/spdlog.h>

#include "App.h"
#include "Paths.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif



const char* WINDOW_TITLE = "Ear Trainer v0.3.0-beta";

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

namespace {

// What each frame needs. Not on main()'s stack: in the web build main()
// returns into the browser's event loop (see emscripten_set_main_loop below)
// and its locals are gone, while frames keep being drawn.
struct MainLoop {
    GLFWwindow* window = nullptr;
    App app;
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
};

MainLoop* g_loop = nullptr;

// One frame: input, UI, draw.
void drawFrame()
{
    GLFWwindow* window = g_loop->window;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    g_loop->app.onUpdate();

    ImGui::Render();
    int display_w, display_h;
    glfwGetFramebufferSize(window, &display_w, &display_h);
    glViewport(0, 0, display_w, display_h);
    const ImVec4& c = g_loop->clear_color;
    glClearColor(c.x * c.w, c.y * c.w, c.z * c.w, c.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
}

#ifdef __EMSCRIPTEN__
// Called by the browser once per display refresh.
void webFrame()
{
    glfwPollEvents();
    drawFrame();
}
#endif

}


int main(int argc, char** argv)
{
    //spdlog::set_level(spdlog::level::debug);
    spdlog::info("EarTrainer v0.4.0-beta");

    g_loop = new MainLoop();
    App& app = g_loop->app;
    app.onStartup(Paths::executableDir());
    
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // OpenGL 3.0 on the desktop; in the browser, the same hints give WebGL 2
    // (OpenGL ES 3.0), which ImGui's OpenGL3 backend also supports.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()); 
    GLFWwindow* window = glfwCreateWindow((int)(600 * main_scale), (int)(500 * main_scale), WINDOW_TITLE, nullptr, nullptr);
    if (window == nullptr)
        return 1;
    g_loop->window = window;

    glfwMakeContextCurrent(window);
#ifndef __EMSCRIPTEN__
    glfwSwapInterval(1); // the browser already syncs frames to the display
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    // Choose the default font ourselves instead of letting ImGui pick one on the
    // first frame: ImGui asserts if its pick would differ on the second frame,
    // which happens on Wayland, where the window's scale is only known after the
    // first frame is drawn. Same rule as ImGui's AddFontDefault() (the pixel
    // font only when text is small), except that on Wayland the scale can't be
    // known here (main_scale is always 1 there), so use the vector font, which
    // looks right at any scale. The browser zooms the page, so use the vector
    // font there too.
    ImGuiIO& io = ImGui::GetIO();
#ifdef __EMSCRIPTEN__
    const bool vector_font = true;
#else
    const bool vector_font = 13.0f * main_scale >= 15.0f || glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
#endif
    if (vector_font)
        io.Fonts->AddFontDefaultVector();
    else
        io.Fonts->AddFontDefaultBitmap();

    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
   
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;

    style.ScaleAllSizes(main_scale);      
    style.FontScaleDpi = main_scale;       

    ImGui_ImplGlfw_InitForOpenGL(window, true);

#ifdef __EMSCRIPTEN__
    // Keep the canvas the size the page gives it (the whole browser window,
    // see web/shell.html), following resizes.
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
#endif

    ImGui_ImplOpenGL3_Init(nullptr);

#ifdef __EMSCRIPTEN__
    // The browser drives the frames. main() returns here and the page keeps
    // running; there is no shutdown (closing the tab ends everything).
    emscripten_set_main_loop(webFrame, 0, false);
    return 0;
#else
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
        {
            ImGui_ImplGlfw_Sleep(10);
            continue;
        }

        drawFrame();
    }

    app.onShutdown();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    delete g_loop;
    return 0;
#endif
}
