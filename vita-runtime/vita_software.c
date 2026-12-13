/* Explicit software-only configuration. Real guest DirectDraw frames go
 * through linux_screen.c and the SDL3 window, never through Vulkan. */
#include "linux_vulkan.h"
#include "linux_log.h"
static jpt_renderer_decision_t decision={JPT_RENDERER_SOFTWARE,JPT_RENDERER_SOFTWARE,0,""};
void lx_vk_configure(const jpt_config_t*c,const char*d){(void)c;(void)d;jpt_renderer_resolve_policy(JPT_RENDERER_SOFTWARE,0,0,0,"Vita has no Vulkan", &decision);}
void lx_vk_set_cli_overrides(const char*r,const char*g){(void)r;(void)g;}
void lx_vk_set_env_renderer(const char*r){(void)r;}
int lx_vk_active(void){return 0;}
const jpt_renderer_decision_t* lx_vk_decision(void){return &decision;}
const char* lx_vk_graphics_notice(void){return "";}
int lx_vk_attach_window(struct SDL_Window*w,uint32_t x,uint32_t y,int f){(void)w;(void)x;(void)y;(void)f;return 0;}
void lx_vk_on_resize(uint32_t w,uint32_t h){(void)w;(void)h;}
void lx_vk_set_fullscreen(int f){(void)f;}
void lx_vk_present_frame(const lx_frame_t*f){(void)f;lx_log("vita","unexpected Vulkan frame");}
void lx_vk_present_scene(const lx_scene_frame_t*f){(void)f;lx_log("vita","unexpected Vulkan scene");}
void lx_vk_shutdown(void){}
void lx_vk_window_failed(const char*w){lx_log("vita","Vulkan disabled: %s",w?w:"");}
