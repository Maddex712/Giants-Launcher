// The actual Android bridge with no running game. Test failure without
// touching the game process, then exercise the two states on a test host.
#include "../android/giants_back.cpp"
#include <cassert>
#include <cstdio>
#include <vector>
static bool shown;
struct Event { int raw; SDL_Scancode scan; bool down; };
static std::vector<Event> keys;
static bool capture(Uint64, Uint32, int raw, SDL_Scancode code, bool down)
{
    keys.push_back({raw,code,down});
    return true;
}
static bool dispatch(void (*fn)(void*), void* data, bool)
{
    fn(data);
    return true;
}
int main()
{
    JNINativeInterface table{};
    table.GetStringUTFChars = [](JNIEnv*, jstring, jboolean*) -> const char* { return "libc.so"; };
    table.ReleaseStringUTFChars = [](JNIEnv*, jstring, const char*) {};
    JNIEnv env{&table};
    assert(!Java_org_arkeyan_launcher_GiantsActivity_bindMenu(&env, nullptr, nullptr));
    assert(!overlay && !key && !schedule && keys.empty());
    puts("PASS no game host exports, bind refused and no synthetic key sent");
    overlay = [] { return shown; };
    key = capture;
    schedule = dispatch;
    for (bool active : {false,true}) {
        shown = active;
        keys.clear();
        assert(Java_org_arkeyan_launcher_GiantsActivity_postBack(nullptr, nullptr));
        assert(keys.size()==2 && keys.front().down && !keys.back().down);
        for (const auto& event:keys) {
            assert(event.raw == (active ? AKEYCODE_ESCAPE : AKEYCODE_F3));
            assert(event.scan == (active ? SDL_SCANCODE_ESCAPE : SDL_SCANCODE_F3));
        }
    }
    puts("PASS test host sends F3 when closed, Escape when open");
}
