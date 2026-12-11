// Ultimate Trainer - plugin entry (owner: Paket A). GPL-3.0-or-later, see LICENSE.
// Copyright (C) 2026 the Ultimate Trainer contributors. Built on ScriptHook VI (modpapi, GPL-3.0-or-later).
//
// shvi_plugin_load: check the ABI, register the keyboard callback, register ScriptMain as a script fiber.
// Quelle: MOD samples/trainer/trainer_main.cpp:368-374.
// Difference to the template: MOD uses shvi_api_compatible() (shvi.h:311-314), which needs the FULL ABI 1.10
// table and would refuse our installed core (ABI 1.7, shvi.log line 1). bauplan §2 wants the trainer to run on
// 1.7 too and to report what is missing, so we check only the major and the ABI 1.0 fields we call here, with
// SHVI_API_HAS (shvi.h:307-309: "Lets a plugin built against a newer minor still run on an older host").
// Newer fields are always tested with SHVI_API_HAS before use (shvi.hpp wrappers do the same).
#include "context.h"
#include "log.h"
#include "modules.h"

#include <shvi/shvi.hpp>

namespace ut {
namespace {
HostCaps g_caps;

// Window thread (shvi.h:120-124): no natives here, only hand the key to Paket B's queue.
void OnKey(std::uint32_t vk, int isDown, void*) { InputOnKey(vk, isDown != 0); }
}  // namespace

const HostCaps& Caps() { return g_caps; }
}  // namespace ut

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* a) {
    if (!a || a->abi_major != SHVI_ABI_MAJOR || !SHVI_API_HAS(a, keyboard_register) || !a->log || !a->script_register ||
        !a->keyboard_register || !a->script_wait)
        return SHVI_E_ABI_MISMATCH;
    shvi::api() = a;  // Quelle: MOD trainer_main.cpp:370

    ut::HostCaps& c = ut::g_caps;
    c.abiMajor = a->abi_major;
    c.abiMinor = a->abi_minor;
    c.apiSize = a->size;
    c.nativeExists = SHVI_API_HAS(a, native_exists) && a->native_exists;
    c.ownerTick = SHVI_API_HAS(a, script_owner_tick) && a->script_owner_tick;
    c.noclipAllowed = a->abi_minor >= 10;  // bauplan §2: NoClip only on the core with the move guard (K1)
    // bauplan §7 start line
    ut::log::Line("load ABI %u.%u size=%u noclip=%s owner_tick=%s native_exists=%s", c.abiMajor, c.abiMinor, c.apiSize,
                  c.noclipAllowed ? "allowed" : "blocked", c.ownerTick ? "yes" : "no", c.nativeExists ? "yes" : "no");

    int rc = a->keyboard_register(&ut::OnKey, nullptr);  // Quelle: MOD trainer_main.cpp:371-372
    if (rc != SHVI_OK) {
        ut::log::Line("load FAILED keyboard_register rc=%d", rc);
        return rc;
    }
    rc = a->script_register(SHVI_THIS_MODULE, ut::ScriptMain, nullptr);  // Quelle: MOD trainer_main.cpp:373
    if (rc != SHVI_OK) ut::log::Line("load FAILED script_register rc=%d", rc);
    return rc;
}
