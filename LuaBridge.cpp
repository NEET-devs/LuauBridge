#include <jni.h>
#include <initializer_list>
#include <cstring>
#include <string>
#include "LuaBridge.h"
#include <mutex>
#include <vector>

#define PATH(name) Java_net_redtoast_neet_parsers_luau_LuauBridge_##name
//#define PATH(name) Java_LuaBridge_##name

#include "lua.h"
#include "luacode.h"
#include "lualib.h"

class Bridge{
    public:
    lua_State* L;
    JavaVM* vm;
    jobject bridge;
    jclass bridge_class;
    int returnBuffer;
    int budget = 0;
    int tickets = 0;
    bool alive = true;
    std::mutex pendingCulledMutex;
    std::vector<jint> pendingCulled;

    Bridge(JNIEnv* env, jobject obj) {
        L = luaL_newstate();
        env->GetJavaVM(&vm);
        bridge = env->NewGlobalRef(obj);
        returnBuffer = 0;
        jclass localClass = env->GetObjectClass(bridge);
        bridge_class = (jclass)env->NewGlobalRef(localClass);
        env->DeleteLocalRef(localClass);
        luaL_openlibs(L);
        std::string toNullify [] = {};//{"os", "dofile", "loadfile", "collectgarbage", "package", "require", "io", "warn"};
        for (auto target : toNullify) {
            lua_pushnil(L);
            lua_setglobal(L, target.c_str());
        }
        lua_pushlightuserdata(L, this);
        lua_setfield(L, LUA_REGISTRYINDEX, "bridge_self");
        lua_pushcfunction(L, newPrint, "print");
        lua_setglobal(L, "print");
    }

    void initRuntime(const char* code, int batchSize, int batches)
    {
        lua_State *co = lua_newthread(L);
        lua_xmove(L, co, 1);
        this -> budget = batches + batchSize;
        lua_singlestep(L, 1);
        lua_callbacks(L)->interrupt = [](lua_State* L, int gc)
        {
            lua_getfield(L, LUA_REGISTRYINDEX, "bridge_self");
            Bridge* bridge = static_cast<Bridge*>(lua_touserdata(L, -1));
            lua_pop(L, 1);
            bridge -> alive = bridge -> isAlive();
        };
        size_t bytesize = 0;
        char* bytecode = luau_compile(code, strlen(code), NULL, &bytesize);
        if (luau_load(L, "Lua", bytecode, bytesize, 0)==LUA_OK)
        {
            log("LuaThread has been created!");
        }
        else
        {
            error(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }

    void tick()
    {
        alive = isAlive();
        tickets = budget;
        while (tickets > 0)
        {
            if (!alive)
            {
                shutDown();
                return;
            }
            switch(lua_resume(L, NULL, 0))
            {
                case LUA_OK:
                    log("LuaThread has ran to completion!");
                    shutDown();
                    return;
                case LUA_YIELD:
                    break;
                default:
                    error(lua_tostring(L, -1));
                    return;
            }
            tickets--;
        }
    }

    void runString(const char* code)
    {
	size_t bytesize = 0;
	char* bytecode = luau_compile(code, strlen(code), NULL, &bytesize);
	luau_load(L, "Test", bytecode, bytesize, 0);
	lua_call(L, 0, 0);
    }

    JNIEnv* getEnv()
    {
        JNIEnv* env;
        vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_8);

        if (env == nullptr) {
            vm->AttachCurrentThread(reinterpret_cast<void**>(&env), nullptr);
        }

        return env;
    }

    void print(std::string str)
    {
        JNIEnv* env = getEnv();
        jmethodID printHandler = env->GetMethodID(bridge_class, "print", "(Ljava/lang/String;)V");
        jstring jstr = env->NewStringUTF(str.c_str());
        env->CallVoidMethod(bridge, printHandler, jstr);
        env->DeleteLocalRef(jstr);
    }

    void error(const char* str)
    {
        JNIEnv* env = getEnv();
        jmethodID printHandler = env->GetMethodID(bridge_class, "error", "(Ljava/lang/String;)V");
        jstring jstr = env->NewStringUTF(str);
        env->CallVoidMethod(bridge, printHandler, jstr);
        env->DeleteLocalRef(jstr);
    }

    void shutDown()
    {
        JNIEnv* env = getEnv();
        jmethodID printHandler = env->GetMethodID(bridge_class, "shutDown", "()V");
        env->CallVoidMethod(bridge, printHandler);
    }

    void log(const char* str)
    {
        JNIEnv* env = getEnv();
        jmethodID printHandler = env->GetMethodID(bridge_class, "log", "(Ljava/lang/String;)V");
        jstring jstr = env->NewStringUTF(str);
        env->CallVoidMethod(bridge, printHandler, jstr);
        env->DeleteLocalRef(jstr);
    }

    bool isAlive()
    {
        JNIEnv* env = getEnv();
        jmethodID printHandler = env->GetMethodID(bridge_class, "isAlive", "()Z");
        return env->CallBooleanMethod(bridge, printHandler);
    }

    int callJava(int id, int amount)
    {
        JNIEnv* env = getEnv();
        jmethodID funcHandler = env->GetMethodID(bridge_class, "functionCall", "(II)I");
        return env->CallIntMethod(bridge, funcHandler, id, amount);
    }

    void cullJava(int id)
    {
        JNIEnv* env = getEnv();
        jmethodID funcHandler = env->GetMethodID(bridge_class, "cullFunction", "(I)V");
        env->CallVoidMethod(bridge, funcHandler, id);
    }

    static int newPrint(lua_State *L) {
        lua_getfield(L, LUA_REGISTRYINDEX, "bridge_self");
        Bridge* bridge = static_cast<Bridge*>(lua_touserdata(L, -1));
        lua_pop(L, 1);
        int n = lua_gettop(L);
        std::string buffer = "";
        for (int i = 1; i <= n; i++) {
            buffer += luaL_tolstring(L, i, NULL);
            lua_pop(L, 1);
            if (i < n)
            {
                buffer += ("    ");
            }
        }
        bridge -> print(buffer);
        return 0;
    }
};

static int javaClosure(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "bridge_self");
    Bridge* bridge = static_cast<Bridge*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    long id = lua_tointeger(L, lua_upvalueindex(2));
    return bridge -> callJava(id, lua_gettop(L));
}

 extern "C" {

JNIEXPORT jlong JNICALL
PATH(create)(JNIEnv* env, jobject obj) {
    return reinterpret_cast<jlong>(new Bridge(env, obj));
}

JNIEXPORT jint JNICALL
PATH(getVersion)(JNIEnv* env, jobject obj) {
    return 1;
}

JNIEXPORT void JNICALL
PATH(initRaw)(JNIEnv* env, jobject obj, jstring code, jint batchSize, jint batches, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    const char* str = env->GetStringUTFChars(code, nullptr);
    bridge -> initRuntime(str, batchSize, batches);
    env->ReleaseStringUTFChars(code, str);
}

JNIEXPORT void JNICALL
PATH(yield)(JNIEnv* env, jobject obj, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_yield(bridge -> L, 0);
}

JNIEXPORT void JNICALL
PATH(tick)(JNIEnv* env, jobject obj, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    bridge -> tick();
}

JNIEXPORT void JNICALL
PATH(pushNil)(JNIEnv* env, jobject obj, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushnil(bridge -> L);
}

JNIEXPORT void JNICALL
PATH(pushBool)(JNIEnv* env, jobject obj, jboolean value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushboolean(bridge -> L, value == JNI_TRUE);
}

JNIEXPORT void JNICALL
PATH(pushInt)(JNIEnv* env, jobject obj, jint value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushinteger(bridge -> L, value);
}

JNIEXPORT void JNICALL
PATH(pushFloat)(JNIEnv* env, jobject obj, jfloat value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushnumber(bridge -> L, value);
}

JNIEXPORT void JNICALL
PATH(pushString)(JNIEnv* env, jobject obj, jstring value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    const char* str = env->GetStringUTFChars(value, nullptr);
    lua_pushstring(bridge -> L, str);
    env->ReleaseStringUTFChars(value, str);
}

JNIEXPORT void JNICALL
PATH(pushFunc)(JNIEnv* env, jobject obj, jint id, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushinteger(bridge -> L, pointer);
    lua_pushinteger(bridge -> L, id);
    lua_pushcclosure(bridge -> L, javaClosure, "java function", 2);
}

JNIEXPORT void JNICALL
PATH(startList)(JNIEnv* env, jobject obj, jint preallc, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_createtable(bridge -> L, preallc, 0);
}

JNIEXPORT void JNICALL
PATH(pushList)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_rawseti(bridge -> L, -2, index);
}

JNIEXPORT void JNICALL
PATH(startTable)(JNIEnv* env, jobject obj, jint preallc, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_createtable(bridge -> L, 0, preallc);
}

JNIEXPORT void JNICALL
PATH(pushPair)(JNIEnv* env, jobject obj, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_settable(bridge -> L, -3);
}

JNIEXPORT void JNICALL
PATH(pushError)(JNIEnv* env, jobject obj, jstring value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    const char* str = env->GetStringUTFChars(value, nullptr);
    lua_pushstring(bridge -> L, str);
    env->ReleaseStringUTFChars(value, str);
    lua_error(bridge -> L);
}

JNIEXPORT void JNICALL
PATH(pop)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pop(bridge -> L, index);
}

JNIEXPORT jint JNICALL
PATH(getType)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    if (lua_iscfunction(bridge -> L, index)) {
        if (lua_getupvalue(bridge -> L, index, 1) != NULL) {
            if (lua_isnumber(bridge -> L, -1) == 1 and lua_tointeger(bridge -> L, -1) == pointer and lua_getupvalue(bridge -> L, index, 2) != NULL){
                if (lua_isnumber(bridge -> L, -1))
                    return -2;
                else
                    lua_pop(bridge -> L, 1);
            }
            lua_pop(bridge -> L, 1);
        }
        return -3;
    }
    return lua_type(bridge -> L, index);
}

JNIEXPORT jboolean JNICALL
PATH(getBool)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return lua_toboolean(bridge -> L, index);
}

JNIEXPORT jint JNICALL
PATH(getInt)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return lua_tointeger(bridge -> L, index);
}

JNIEXPORT jfloat JNICALL
PATH(getFloat)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return lua_tonumber(bridge -> L, index);
}

JNIEXPORT jstring JNICALL
PATH(getString)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    jstring jstr = env->NewStringUTF(lua_tostring(bridge -> L, index));
    return jstr;
}

JNIEXPORT jint JNICALL
PATH(pullTable)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    lua_pushnil(bridge -> L);
    return lua_objlen(bridge -> L, index);
}

JNIEXPORT jlong JNICALL
PATH(tableIdentity)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return (jlong)(intptr_t)lua_topointer(bridge->L, index);
}

JNIEXPORT jboolean JNICALL
PATH(nextTable)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return lua_next(bridge -> L, index) != 0;
}

JNIEXPORT jint JNICALL
PATH(absoluteIndex)(JNIEnv* env, jobject obj, jint index, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    return lua_absindex(bridge -> L, index);
}

JNIEXPORT void JNICALL
PATH(setGlobal)(JNIEnv* env, jobject obj, jstring value, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    const char* str = env->GetStringUTFChars(value, nullptr);
    lua_setglobal(bridge -> L, str);
    env->ReleaseStringUTFChars(value, str);
}

JNIEXPORT void JNICALL
PATH(runString)(JNIEnv* env, jobject obj, jstring code, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    const char* str = env->GetStringUTFChars(code, nullptr);
    bridge -> runString(str);
    env->ReleaseStringUTFChars(code, str);
}

JNIEXPORT void JNICALL
PATH(release)(JNIEnv* env, jobject obj, jlong pointer) {
    Bridge* bridge = reinterpret_cast<Bridge*>(pointer);
    env->DeleteGlobalRef(bridge->bridge);
    env->DeleteGlobalRef(bridge->bridge_class);
    lua_close(bridge -> L);
    delete bridge;
}
}