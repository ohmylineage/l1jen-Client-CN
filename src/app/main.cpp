// 跨平台 Lineage 客户端（交付项 1–4：登录、角色、走动、聊天与状态）。
#include <SDL3/SDL_main.h>  // Windows：GUI 子系统用 WinMain（WIN32_EXECUTABLE）；macOS 不受影响
#include "app/app.h"

// 程序入口。
int main(int, char**) {
    lin::App app;
    if (!lin::iniciar_app(app)) {
        lin::cerrar_app(app);
        return 1;
    }
    lin::bucle_app(app);
    lin::cerrar_app(app);
    return 0;
}
