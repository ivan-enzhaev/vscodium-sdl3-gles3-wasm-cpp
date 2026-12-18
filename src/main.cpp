#define SDL_MAIN_USE_CALLBACKS 1
#include <GLES3/gl3.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <array>

struct AppState
{
    SDL_Window *window = nullptr;
    SDL_GLContext gl_context = nullptr;
    GLuint program = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
};

namespace
{
GLuint compile_shader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512] {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        SDL_Log("Shader compilation failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

GLuint create_program(const char *vs_src, const char *fs_src)
{
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
    if (!vs || !fs)
    {
        if (vs)
            glDeleteShader(vs);
        if (fs)
            glDeleteShader(fs);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[512] {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        SDL_Log("Program linking failed: %s", log);
        glDeleteProgram(program);
        return 0;
    }

    return program;
}
} // namespace

SDL_AppResult SDL_AppInit(void **appstate, int /*argc*/, char * /*argv*/[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL initialization failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    // Request an OpenGL ES 3.0 context (maps to WebGL 2.0 in browsers)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    auto *state = new AppState {};
    *appstate = state;

    state->window = SDL_CreateWindow("SDL3 OpenGL ES 3.0 WebAssembly (C++)", 800, 600, SDL_WINDOW_OPENGL);
    if (!state->window)
    {
        SDL_Log("Failed to create window: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    state->gl_context = SDL_GL_CreateContext(state->window);
    if (!state->gl_context)
    {
        SDL_Log("Failed to create OpenGL ES 3.0 context: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_GL_MakeCurrent(state->window, state->gl_context);
    SDL_GL_SetSwapInterval(1);

    const char *vertex_shader_src =
        "#version 300 es\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec3 aColor;\n"
        "out vec3 vColor;\n"
        "void main()\n"
        "{\n"
        "    gl_Position = vec4(aPos, 1.0);\n"
        "    vColor = aColor;\n"
        "}\n";

    const char *fragment_shader_src =
        "#version 300 es\n"
        "precision mediump float;\n"
        "in vec3 vColor;\n"
        "out vec4 FragColor;\n"
        "void main()\n"
        "{\n"
        "    FragColor = vec4(vColor, 1.0);\n"
        "}\n";

    state->program = create_program(vertex_shader_src, fragment_shader_src);
    if (!state->program)
    {
        return SDL_APP_FAILURE;
    }

    // Triangle vertex positions (x, y, z) and RGB colors (r, g, b)
    constexpr std::array<float, 18> vertices = {
        0.0f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f,   // top (red)
        -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f, // bottom left (green)
        0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 1.0f   // bottom right (blue)
    };

    // Create and bind VAO and VBO
    glGenVertexArrays(1, &state->vao);
    glGenBuffers(1, &state->vbo);

    glBindVertexArray(state->vao);

    glBindBuffer(GL_ARRAY_BUFFER, state->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);

    constexpr auto stride = static_cast<GLsizei>(6 * sizeof(float));

    // Position attribute (location = 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    glEnableVertexAttribArray(0);

    // Color attribute (location = 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void *>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glViewport(0, 0, 800, 600);

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void * /*appstate*/, SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT)
    {
        return SDL_APP_SUCCESS;
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto *state = static_cast<AppState *>(appstate);

    // Clear background (dark slate)
    glClearColor(0.118f, 0.133f, 0.165f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Draw the RGB triangle using the VAO
    glUseProgram(state->program);
    glBindVertexArray(state->vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    SDL_GL_SwapWindow(state->window);

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult /*result*/)
{
    if (appstate)
    {
        auto *state = static_cast<AppState *>(appstate);
        if (state->vao)
        {
            glDeleteVertexArrays(1, &state->vao);
        }
        if (state->vbo)
        {
            glDeleteBuffers(1, &state->vbo);
        }
        if (state->program)
        {
            glDeleteProgram(state->program);
        }
        if (state->gl_context)
        {
            SDL_GL_DestroyContext(state->gl_context);
        }
        if (state->window)
        {
            SDL_DestroyWindow(state->window);
        }
        delete state;
    }
}
