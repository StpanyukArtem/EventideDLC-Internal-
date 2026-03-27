#include <list>
#include <vector>
#include <string.h>
#include <pthread.h>
#include <thread>
#include <cstring>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <link.h>
#include <set>
#include <libgen.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sys/mman.h>
#include <dirent.h>
#include <map>

#include "offsets.h"
#include "KittyMemory/MemoryPatch.h"
#include "Includes/Logger.h"
#include "oxorany/include.h"
#include "Includes/Utils.h"
#include "Color.h"

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_android.h"

#define targetLibName oxorany("libunity.so")
#define libil2cpp oxorany("libunity.so")

int glHeight, glWidth;
bool setup;
uintptr_t address;
uintptr_t il2cpp_base;
uintptr_t il2cpp_addr = oxorany(0x0);
uintptr_t shared_base = oxorany(0x0);
int skin_ids[] = { oxorany(31004), oxorany(31001), oxorany(44902) };

#include "map/Map.hpp"
#include "information.h"
#include "xdl/include/xdl.h"
#include "logs.h"
#include "SkinChanger/main.h"
#include "Xhook/xhook.h"
#include "sdk/score_extensions.h"
#include "sdk/player_controller.h"
#include "sdk/photon_player.h"
#include "sdk/transform.h"
#include "sdk/camera.h"
#include "sdk/material.h"
#include "sdk/resources.h"
#include "sdk/renderer.h"
#include "sdk/planted_bomb_controller.h"
#include "render/oh no render is esp.h"
#include "render/bomb hack.h"
#include "il2cpp/il2cpp.h"
#include "hooks.h"
#include "menus.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "Eventide", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "Eventide", __VA_ARGS__)

void PatchHex(uintptr_t addr, const uint8_t* bytes, size_t size)
{
	mprotect((void*)(addr & ~0xFFF), 0x1000, PROT_READ | PROT_WRITE | PROT_EXEC);

	for (size_t i = 0; i < size; i++)
		*(uint8_t*)(addr + i) = bytes[i];
}

class InternalPatch
{
public:
	InternalPatch(uintptr_t baseAddr, size_t size, const uint8_t* patchData)
	{
		addr = baseAddr;
		patchSize = size;
		memcpy(patchBytes, patchData, size);
		isPatched = false;
		memset(originalBytes, 0, sizeof(originalBytes));
	}

	void Modify()
	{
		if (!isPatched)
		{
			memcpy(originalBytes, (void*)addr, patchSize);
			PatchHex(addr, patchBytes, patchSize);
			isPatched = true;
		}
	}

	void Restore()
	{
		if (isPatched)
		{
			PatchHex(addr, originalBytes, patchSize);
			isPatched = false;
		}
	}

private:
	uintptr_t addr;
	size_t patchSize;
	uint8_t patchBytes[16]{};
	uint8_t originalBytes[16]{};
	bool isPatched;
};

struct Patches
{
	InternalPatch* win = nullptr;
	InternalPatch* money = nullptr;
	InternalPatch* antigrenade = nullptr;
	InternalPatch* friendlyfire = nullptr;
};

Patches hexPatches;

void SetupImgui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)glWidth, (float)glHeight);
    ImGui::StyleColorsDark();
	
	ImFontConfig font_cfg;
    _main = io.Fonts->AddFontFromMemoryTTF(Font, sizeof(Font), 35, &font_cfg);
    _main1 = io.Fonts->AddFontFromMemoryTTF(Font, sizeof(Font), 25, &font_cfg);
	verdana = io.Fonts->AddFontFromMemoryTTF(verdana_data, sizeof verdana_data, 13 * 2, NULL, io.Fonts->GetGlyphRangesCyrillic());
	
	ImGui::GetStyle().WindowRounding = 6;
    ImGui::GetStyle().WindowBorderSize = 0;
    ImGui::GetStyle().ChildRounding = 6;
    
    ImGui_ImplOpenGL3_Init(oxorany("#version 300 es"));
    font_cfg.SizePixels = 22.0f;
    io.Fonts->AddFontDefault(&font_cfg);
    ImGui::GetStyle().ScaleAllSizes(2.3f);
}

void menus() {
	if (info_bool::draw_check)
		ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(glWidth / 2, glHeight / 2), info_int::silent_fov / 0.5, ImGui::ColorConvertFloat4ToU32(ImVec4(255, 255, 255, 1)));
	ImGui::SetNextWindowSize(ImVec2(900, 522), ImGuiCond_FirstUseEver);
	ImGui::Begin(oxorany("Eventide Mod | t.me/eventidecheats"));

	if (ImGui::CollapsingHeader(oxorany("VISUAl"))) {
		ImGui::Checkbox(oxorany(" Render Players "), &info_bool::render_esp);
		ImGui::Checkbox(oxorany(" Render Box "), &info_bool::render_box);
	}

	if (ImGui::CollapsingHeader(oxorany("AIM"))) {
		ImGui::Checkbox(oxorany(" enable "), &info_bool::silent_enable);
		ImGui::Checkbox(oxorany(" visible check "), &info_bool::silent_check);
		ImGui::SliderInt(oxorany(" fov "), &info_int::silent_fov, 0, 360);
		ImGui::Checkbox(oxorany(" fov :: draw "), &info_bool::draw_check);
		ImGui::Combo(oxorany(" bone "), &info_combo::ch_bone, info_combo::bones, IM_ARRAYSIZE(info_combo::bones));
	}

	if (ImGui::CollapsingHeader(oxorany("FUN"))) {
		ImGui::Checkbox(oxorany(" third person "), &info_bool::third_tps);
		if (info_bool::third_tps) {
			ImGui::SliderFloat(oxorany(" tps offset "), &info_float::tps_offset, 0, 5);
		}
		ImGui::Checkbox(oxorany(" bunny hope "), &info_bool::bhop);
		if (info_bool::bhop)
			ImGui::SliderFloat(oxorany(" bhop offset "), &info_float::bhop_offset, 0, 5);
		ImGui::Checkbox(oxorany(" infinity ammo "), &info_bool::ammo);
		ImGui::Checkbox(oxorany(" rapid fire "), &info_bool::rapid_fire);
		ImGui::Checkbox(oxorany(" no recoil "), &info_bool::no_recoil);
		ImGui::Checkbox(oxorany(" auto win "), &info_bool::autowin);
	}
	if (ImGui::CollapsingHeader(oxorany("SKINS"))) {
		ImGui::Combo("Select Skin", &info_combo::selected_skin_id, info_combo::skin_names, info_combo::skin_count);

		if (ImGui::Button("Change Skin")) {
			change(info_combo::skin_ids[info_combo::selected_skin_id]);
		}
	}
}

EGLBoolean (*old_eglSwapBuffers)(EGLDisplay dpy, EGLSurface surface);
EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    eglQuerySurface(dpy, surface, EGL_WIDTH, &glWidth);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &glHeight);

    if (!setup) {
        SetupImgui();
        setup = oxorany(true);
    }

    ImGuiIO &io = ImGui::GetIO();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
	
    menus();
	render();
	logs::render(ImGui::GetIO().DisplaySize, ImGui::GetBackgroundDrawList(), oxorany(16));
	hit_function();
	
    ImGui::EndFrame();
    ImGui::Render();
    glViewport(oxorany(0), oxorany(0), (int)io.DisplaySize.x, (int)io.DisplaySize.y);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    return old_eglSwapBuffers(dpy, surface);
}

bool contains(std::string in, std::string target) {
    if(strstr(in.c_str(), target.c_str())) {
        return oxorany(true);
    }
    return oxorany(false);
}

void got_plt_hook() {
	uintptr_t got = libunity_base + Offsets::Hooks::got_eglSwapBuffers;
	uintptr_t old_addr = *(uintptr_t*)got;
	old_eglSwapBuffers = (decltype(old_eglSwapBuffers))old_addr;
	mprotect((void*)(got & ~0xFFF), 0x1000, PROT_READ | PROT_WRITE);
	*(uintptr_t*)got = (uintptr_t)&hook_eglSwapBuffers;
}

#if defined (__aarch64__)

#define RETURN _("C0 03 5F D6")
#define NOP _("1F 20 03 D5")
#define TRUE _("20 00 80 D2 C0 03 5F D6")
#define FALSE _("00 00 80 D2 C0 03 5F D6")

#else

#define RETURN _("1E FF 2F E1")
#define TRUE _("01 00 A0 E3 1E FF 2F E1")
#define FALSE _("00 00 A0 E3 1E FF 2F E1")

#endif

void *hack_thread(void *) {
	while (!isLibraryLoaded("libunity.so")) {
		sleep(1);
	}

	il2cpp_base = findLibrary("libunity.so");
	libunity_base = findLibrary("libunity.so");

	InitIl2CppAPI();
	got_plt_hook();

	LOGI("il2cpp_base = 0x%lX", il2cpp_base);
	LOGI("libunity_base = 0x%lX", libunity_base);

	// Initialize function pointers using offsets
	get_transform = (void* (*)(void*)) (libunity_base + Offsets::Unity::get_transform);
	get_position = (vectors::vector3(*)(void*)) (libunity_base + Offsets::Unity::get_position);
	get_camera = (void* (*)()) (libunity_base + Offsets::Unity::get_camera);
	worldtoscreenpoint = (vectors::vector3(*)(void*, vectors::vector3)) (libunity_base + Offsets::Unity::worldtoscreenpoint);
	get_forward = (vectors::vector3(*)(void*)) (libunity_base + Offsets::Unity::get_forward);
	set_position = (void (*)(void*, vectors::vector3)) (libunity_base + Offsets::Unity::set_position);
	get_BipedMap = (void* (*)(void*))(libunity_base + Offsets::Game::get_BipedMap);
	Linecast = (bool (*)(vectors::vector3, vectors::vector3, int)) (libunity_base + Offsets::Game::Linecast);
	GetHealth = (decltype(GetHealth))(libunity_base + Offsets::Game::GetHealth);
	set_localEulerAngles = decltype(set_localEulerAngles)(libunity_base + Offsets::Unity::set_localEulerAngles);
	set_eulerAngles = decltype(set_eulerAngles)(libunity_base + Offsets::Unity::set_eulerAngles);
	set_localScale = (void (*)(void*, vectors::vector3)) (libunity_base + Offsets::Unity::set_localScale);
	uScreen_get_width = (get_width_t)(libunity_base + Offsets::Unity::uScreen_get_width);
	uScreen_get_height = (get_height_t)(libunity_base + Offsets::Unity::uScreen_get_height);

	FindShader = (void* (*)(monoString*)) (libunity_base + Offsets::Rendering::FindShader);
	new_material = (void (*)(void*, void*)) (libunity_base + Offsets::Rendering::new_material);
	set_material = (void (*)(void*, void*)) (libunity_base + Offsets::Rendering::set_material);
	get_material = (void* (*)(void*)) (libunity_base + Offsets::Rendering::get_material);
	get_materials = (decltype(get_materials))(libunity_base + Offsets::Rendering::get_materials);
	set_materials = (decltype(set_materials))(libunity_base + Offsets::Rendering::set_materials);
	set_texture = (decltype(set_texture))(libunity_base + Offsets::Rendering::set_texture);
	get_texture = (decltype(get_texture))(libunity_base + Offsets::Rendering::get_texture);
	get_type = (decltype(get_type))(libunity_base + Offsets::Game::get_type);
	find_objects = (decltype(find_objects))(libunity_base + Offsets::Game::find_objects);
	has_property = (decltype(has_property))(libunity_base + Offsets::Rendering::has_property);
	SetIntMaterial = (void (*)(void*, monoString*, int)) (libunity_base + Offsets::Rendering::SetIntMaterial);
	SetColorMaterial = (void (*)(void*, monoString*, ImColor))(libunity_base + Offsets::Rendering::SetColorMaterial);
	get_SkinnedMeshRenderer = (decltype(get_SkinnedMeshRenderer))(libunity_base + Offsets::Rendering::get_SkinnedMeshRenderer);
	SetFloatMaterial = (decltype(SetFloatMaterial))(libunity_base + Offsets::Rendering::SetFloatMaterial);
	objectswin = decltype(objectswin)(libunity_base + Offsets::Game::objectswin);

	// Initialize patches using offsets
	hexPatches.win = new InternalPatch(libunity_base + Offsets::Patches::win_patch, 8, (uint8_t[]) { 0xE0, 0xE1, 0x84, 0xD2, 0xC0, 0x03, 0x5F, 0xD6 });
	hexPatches.money = new InternalPatch(libunity_base + Offsets::Patches::money_patch, 8, (uint8_t[]) { 0x20, 0x00, 0x80, 0xD2, 0xC0, 0x03, 0x5F, 0xD6 });
	hexPatches.antigrenade = new InternalPatch(libunity_base + Offsets::Patches::antigrenade_patch, 8, (uint8_t[]) { 0x20, 0x00, 0x80, 0xD2, 0xC0, 0x03, 0x5F, 0xD6 });
	hexPatches.friendlyfire = new InternalPatch(libunity_base + Offsets::Patches::friendlyfire_patch, 8, (uint8_t[]) { 0x20, 0x00, 0x80, 0xD2, 0xC0, 0x03, 0x5F, 0xD6 });

	void* delegate_input_touch1 = (void*)(libunity_base + Offsets::Hooks::delegate_input_touch);
	while (!*(void**)delegate_input_touch1) {
		sleep(1);
	}
	bool touch = icall_hook(delegate_input_touch1, "UnityEngine.Input::get_touchCount()", hooks::input_get_touchCount, &hooks::old_input_get_touchCount, "libunity");

	Il2CppClass* klass12 = GetClassFromA("Assembly-CSharp", "Axlebolt.Standoff.Player", "PlayerController");
	bool hooked11 = method_hook(klass12, "LateUpdate", hooks::player_controller_late_update, &hooks::old_player_controller_late_update, 0);

	Il2CppClass* klass1 = GetClassFromA("Assembly-CSharp", "Axlebolt.Standoff.Player", "PlayerController");
	bool hooked = method_hook(klass1, "Update", hooks::player_controller_update, &hooks::old_player_controller_update, 0);

	void* call_raycast = (void*)(libunity_base + Offsets::Hooks::call_raycast);
	while (call_raycast == nullptr) {
		sleep(1);
	}

	bool ok11 = icall_hook(call_raycast, "UnityEngine.PhysicsScene::Internal_Raycast_Injected(UnityEngine.PhysicsScene&,UnityEngine.Ray&,System.Single,UnityEngine.RaycastHit&,System.Int32,UnityEngine.QueryTriggerInteraction)", hooks::hk_raycast, &hooks::orig_raycast, "libunity");

	Il2CppClass* klass11 = GetClassFromA("Assembly-CSharp", "Axlebolt.Standoff.Controls", "PlayerControls");
	bool hooked2 = method_hook(klass11, "Update", hooks::updatepl1, &hooks::orig_updatepl1, 0);
	
    pthread_exit(nullptr);
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t hacks;
    pthread_create(&hacks, NULL, hack_thread, NULL);
}
