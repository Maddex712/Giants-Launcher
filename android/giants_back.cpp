// The local game exports the Toy Box host API (lib/forge/runtime/host/toybox.h).
// Ask on SDL's game thread, since the menu model belongs to that thread.
#include <android/keycodes.h>
#include <dlfcn.h>
#include <jni.h>
#include <SDL3/SDL_scancode.h>

namespace {
using Main = bool (*)(void (*)(void*), void*, bool);
using Key = bool (*)(Uint64, Uint32, int, SDL_Scancode, bool);
Main schedule;
Key key;
bool (*overlay)();

void back(void*)
{
    const bool open = overlay();
    const int raw = open ? AKEYCODE_ESCAPE : AKEYCODE_F3;
    const auto code = open ? SDL_SCANCODE_ESCAPE : SDL_SCANCODE_F3;
    // Match Android's SDL keyboard driver (SDL_DEFAULT_KEYBOARD_ID = 1).
    key(0, 1, raw, code, true);
    key(0, 1, raw, code, false);
}
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_arkeyan_launcher_GiantsActivity_bindMenu(JNIEnv* env, jclass, jstring library)
{
    const char* path = env->GetStringUTFChars(library, nullptr);
    if (!path) return false;
    void* game = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
    env->ReleaseStringUTFChars(library, path);
    if (!game) return false;
    schedule = reinterpret_cast<Main>(dlsym(game, "SDL_RunOnMainThread"));
    overlay = reinterpret_cast<bool (*)()>(dlsym(game, "_Z17ToyboxOverlayOpenv"));
    key = reinterpret_cast<Key>(dlsym(game, "SDL_SendKeyboardKey"));
    dlclose(game); // GiantsActivity keeps its System.load reference.
    return schedule && overlay && key;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_arkeyan_launcher_GiantsActivity_postBack(JNIEnv*, jclass)
{
    return schedule(back, nullptr, false);
}
