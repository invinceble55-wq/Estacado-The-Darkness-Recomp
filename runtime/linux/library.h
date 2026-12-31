#pragma once
#include <filesystem>
#include <stdexcept>
#include <dlfcn.h>

struct Library {
    void* handle;
    explicit Library(const std::filesystem::path& path) : handle(dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL)) {
        if (!handle) throw std::runtime_error(dlerror());
    }
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    ~Library() { dlclose(handle); }
    template<class T = void*> T get(const char* name) const {
        auto ptr = dlsym(handle, name);
        if (!ptr) throw std::runtime_error(dlerror());
        return reinterpret_cast<T>(ptr);
    }
};
