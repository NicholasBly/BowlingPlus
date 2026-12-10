#pragma once
#import <Foundation/Foundation.h>
#include "Platform.h"   // Str (std::string), Fmt, BFNow, Json: the plain C++ the game code shares with Android
#include <stdint.h>
#include <stddef.h>

// Minimal IL2CPP object layouts (64-bit)
struct Il2CppObject { void *klass; void *monitor; };
struct Il2CppArray  { Il2CppObject obj; void *bounds; uintptr_t max_length; };  // elements start at +0x20
struct Il2CppString { Il2CppObject obj; int32_t length; uint16_t chars[1]; };
struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };

typedef void Il2CppClass;
typedef void MethodInfo;
typedef void FieldInfo;

// Everything is looked up BY NAME while the game runs (no hard-coded addresses),
// so small game updates usually don't break the tweak.
namespace IL {
    bool Ready();   // IL2CPP is up and Assembly-CSharp is loaded (checks at most once a second)
    void *Api(const char *name);   // any exported il2cpp_* function by name (nullptr if missing)

    Il2CppClass *FindClass(const char *ns, const char *name);
    // First method called `name` with `argc` parameters (also searches parent classes).
    // p0 / p1 optionally pin the parameter types, e.g. "System.Type", "System.Byte[]".
    const MethodInfo *FindMethod(Il2CppClass *k, const char *name, int argc,
                                 const char *p0 = nullptr, const char *p1 = nullptr);
    // every parameter's type name (types[argc]; nullptr = any), for overloads FindMethod can't tell apart
    const MethodInfo *FindMethodSig(Il2CppClass *k, const char *name, int argc, const char *const *types);
    int FieldOffset(Il2CppClass *k, const char *name);          // -1 if missing
    bool FieldTypeName(Il2CppClass *k, const char *name, char *out, size_t size);   // e.g. "System.Int32"
    FieldInfo *StaticField(Il2CppClass *k, const char *name);   // runs the class constructor first
    void StaticRead(FieldInfo *f, void *out);
    void StaticWrite(FieldInfo *f, void *value);
    const char *ClassName(Il2CppClass *k);

    Il2CppObject *TypeOf(Il2CppClass *k);                        // System.Type object
    Il2CppClass  *ClassOf(void *obj);

    // Calls C# through il2cpp_runtime_invoke, which catches C# exceptions for us.
    Il2CppObject *Invoke(const MethodInfo *m, void *obj, void **args, bool *ok = nullptr);
    bool InvokeBool(const MethodInfo *m, void *obj, void **args, bool fallback);
    int  InvokeInt (const MethodInfo *m, void *obj, void **args, int fallback);
    void *Unbox(Il2CppObject *boxed);

    Il2CppString *NewString(const char *utf8);
    NSString     *NSStr(void *il2cppString);    // for the iOS menu
    Str           Text(void *il2cppString);     // UTF-8 ("" for null), as on Android
    Il2CppArray  *NewArray(Il2CppClass *elementClass, size_t length);
    Il2CppObject *NewObject(Il2CppClass *k);

    // GC handles are POINTER-sized in this game's Unity (6000.x). v1.0.0 kept them in
    // 32 bits, which chopped the address in half and froze the game on the loading screen.
    typedef uintptr_t GCHandle;
    GCHandle Keep(void *obj);        // strong GC handle (object can't be garbage collected)
    void     Release(GCHandle handle);
    void    *Target(GCHandle handle);

    bool Alive(void *unityObject);   // UnityEngine.Object whose native side still exists

    template <typename T> inline T &At(void *obj, int offset) { return *(T *)((char *)obj + offset); }
    inline void  *Data(Il2CppArray *a) { return (char *)a + sizeof(Il2CppArray); }
    inline size_t Len(Il2CppArray *a) { return a ? (size_t)a->max_length : 0; }
}
