#include "Window.h"
#include "Log.h"
#include "Engine.h"

Window::Window() : Module()
{
	window = nullptr;
	context = nullptr;
	name = "window";
}

// Destructor
Window::~Window()
{
}

// Called before render is available

bool Window::Awake()
{
    LOG("Init SDL window & surface");

    if (SDL_Init(SDL_INIT_VIDEO) != true)
    {
        LOG("SDL_VIDEO could not initialize! SDL_Error: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);

    // Window configuration
    width = 1280;
    height = 720;
    scale = 1;

    // Keep the window resizable when running in windowed mode.
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;

    window = SDL_CreateWindow(
        "Super Engine",
        width,
        height,
        flags
    );

    if (window == nullptr)
    {
        LOG("Window could not be created! SDL_Error: %s", SDL_GetError());
        return false;
    }

    context = SDL_GL_CreateContext(window);

    if (context == nullptr)
    {
        LOG("OpenGL context could not be created! SDL_Error: %s", SDL_GetError());
        return false;
    }

    SDL_GL_MakeCurrent(window, context);
    SDL_GL_SetSwapInterval(1);

    SDL_SetWindowPosition(
        window,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED
    );

    SDL_ShowWindow(window);

    return true;
}


// Called before quitting
bool Window::CleanUp()
{
	LOG("Destroying SDL window and quitting all SDL systems");

	// Destroy window
	if (context != nullptr)
	{
		SDL_GL_DestroyContext(context);
		context = nullptr;
	}

	if (window != nullptr)
	{
		SDL_DestroyWindow(window);
		window = nullptr;
	}

	// Quit SDL subsystems
	SDL_Quit();
	return true;
}

// Set new window title
void Window::SetTitle(const char* new_title)
{
	//title.create(new_title);
	SDL_SetWindowTitle(window, new_title);
}

void Window::GetWindowSize(int& width, int& height) const
{
	width = this->width;
	height = this->height;
}

int Window::GetScale() const
{
	return scale;
}

SDL_Window* Window::GetWindow() const
{
	return window;
}

SDL_GLContext Window::GetContext()
{
	return context;
}

void Window::SwapBuffers()
{
	SDL_GL_SwapWindow(window);
}