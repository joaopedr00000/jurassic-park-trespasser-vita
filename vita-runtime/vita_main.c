/* Native executable entry. No reconstructed menu: only the original guest's
 * frames, after strict retail executable hash check in lx_boot_headless. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <psp2/kernel/sysmem.h>
#include "linux_boot.h"
#include "linux_log.h"
#include "linux_settings.h"
#include "jpt_user_data.h"
#include "jpt_config.h"
#include "jpt_fs.h"
#include "guest_abi.h"
unsigned int _newlib_heap_size_user=256u*1024u*1024u;
extern uint32_t jpt_vita_guest_budget(void);
static void memory_report(void){
    SceKernelFreeMemorySizeInfo info={0};info.size=sizeof info;
    int rc=sceKernelGetFreeMemorySize(&info);
    lx_log("vita","MEMORY heap=%u guest_budget=%u user_free=%d cdram_free=%d query_rc=%d",_newlib_heap_size_user,jpt_vita_guest_budget(),rc>=0?info.size_user:-1,rc>=0?info.size_cdram:-1,rc);
}
#define ROOT "ux0:data/trespasser-vita"
static unsigned menu_frames;
static void frame_hook(unsigned n,void*u){
    (void)u;
    if(n==1||n==120)lx_log("vita","ENGINE_FRAME %u",n);
    guest_ui_view_t view;
    if(guest_ui_probe(&view)&&view.kind==GUEST_WND_MAIN_MENU){
        if(++menu_frames==1||menu_frames==120)
            lx_log("vita","ORIGINAL_MAIN_MENU frame=%u count=%u vtable=%08x",n,menu_frames,view.top_vtable);
    }
}
int main(int argc,char**argv){
    (void)argc;(void)argv;
    jpt_make_dirs(ROOT);jpt_make_dirs(ROOT "/logs");jpt_make_dirs(ROOT "/user_data");jpt_make_dirs(ROOT "/user_data/saves");jpt_make_dirs(ROOT "/user_data/cache");
    lx_log_open(ROOT "/logs",ROOT "/logs/engine-boot.log");
    lx_log("vita","ENGINE_ENTRY native ARMv7 lift116 software renderer");
    memory_report();
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO)){lx_log("vita","SDL init failed: %s",SDL_GetError());return 1;}
    const char* keys[]={JPT_KEY_RENDERER,JPT_KEY_WINDOW_SIZE,JPT_KEY_SKIP_INTRO};
    const char* vals[]={"software","960x544","on"};
    lx_settings_set_overrides(keys,vals,3);
    lx_boot_options_t options;lx_boot_result_t result;
    lx_boot_options_init(&options,ROOT,"en-116",ROOT "/user_data",ROOT "/user_data/saves",lx_sdl_backend(),1);
    options.settings_file=ROOT "/user_data/trespasser.ini";
    options.use_features=1;options.use_gamepad=1;options.play_videos=0;options.frame_hook=frame_hook;
    lx_boot_status_t status=lx_boot_headless(&options,&result);
    lx_log("vita","ENGINE_RESULT %s detail=%s eip=%08x imports=%u/%u",lx_boot_status_name(status),result.detail,result.guest_eip,result.imports_implemented,result.imports_total);
    if(options.backend)options.backend->destroy(options.backend);
    if(status!=LX_BOOT_EXITED){
       const char* msg=status==LX_BOOT_DATA_UNAVAILABLE?"Copy the original English 1.0.116 game files to ux0:data/trespasser-vita. See logs/engine-boot.log.":result.detail;
       SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Trespasser engine",msg,NULL);
    }
    SDL_Quit();lx_log_close();return status==LX_BOOT_EXITED?lx_boot_process_exit_code(&result):1;
}
