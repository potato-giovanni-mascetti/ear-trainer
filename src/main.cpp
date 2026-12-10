#include <string>
#include <array>
#include <stdio.h>
#include <filesystem>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include "AudioManager.h"
#include "IntervalGameManager.h"

#include "App.h"



const char* WINDOW_TITLE = "Ear Trainer";

// Folder containing the executable, worked out from argv[0] so it is
// cross-platform. Must run before anything changes the working directory,
// since a relative argv[0] is resolved against it. Falls back to the working
// directory when argv[0] has no folder part (e.g. launched via PATH).
static std::filesystem::path getExecutableDir(const char* argv0)
{
    std::error_code ec;
    if (argv0 != nullptr && argv0[0] != '\0') {
        std::filesystem::path exe = std::filesystem::absolute(argv0, ec);
        if (!ec && exe.has_parent_path() && std::filesystem::path(argv0).has_parent_path())
            return exe.parent_path();
    }
    std::filesystem::path cwd = std::filesystem::current_path(ec);
    return ec ? std::filesystem::path(".") : cwd;
}

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}




int main(int argc, char** argv)
{

    App app;
    app.onStartup(getExecutableDir(argc > 0 ? argv[0] : nullptr));
    
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()); 
    GLFWwindow* window = glfwCreateWindow((int)(600 * main_scale), (int)(500 * main_scale), WINDOW_TITLE, nullptr, nullptr);
    if (window == nullptr)
        return 1;

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); 

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    // Choose the default font ourselves instead of letting ImGui pick one on the
    // first frame: ImGui asserts if its pick would differ on the second frame,
    // which happens on Wayland, where the window's scale is only known after the
    // first frame is drawn. Same rule as ImGui's AddFontDefault() (the pixel
    // font only when text is small), except that on Wayland the scale can't be
    // known here (main_scale is always 1 there), so use the vector font, which
    // looks right at any scale.
    ImGuiIO& io = ImGui::GetIO();
    if (13.0f * main_scale >= 15.0f || glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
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

    ImGui_ImplOpenGL3_Init(nullptr);
  
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

  
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
        {
            ImGui_ImplGlfw_Sleep(10);
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        app.onUpdate();
            
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    app.onShutdown();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

 
    return 0;
}