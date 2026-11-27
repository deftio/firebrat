// xelp configuration overrides (enabled by -DXELP_CONFIG_OVERRIDE in platformio.ini).
// Included by xelpcfg.h after its defaults: #undef, then #define.
#pragma once

// Long enough for `wifi "<32-char SSID>" "<63-char password>"` and the
// `act {json}` lines the live camera page sends back.
#undef  XELP_CMDBUFSZ
#define XELP_CMDBUFSZ     256

// One prompt per instance (USB and Bluetooth each set their own).
#undef  XELP_CLI_PROMPT
#define XELP_CLI_PROMPT   (ths->mpPrompt)

// Room for Firebrat's 21 commands (XelpArduino.h defaults to 16; it includes
// xelp.h, and so this file, before applying that default).
#undef  XELP_MAX_CLI_CMDS
#define XELP_MAX_CLI_CMDS 32

// Not used: pass-through mode.
#undef  XELP_ENABLE_THR
