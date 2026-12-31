// Optional presentation assertion, confined to a mapped window of this process.
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_events.h>
#include <atomic>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
// Xvfb has no window manager generating input or expose events. Blocking
// on SDL_RunOnMainThread can therefore outlive the scanout deadline. Queue
// one lookup at a time and wake the probe's own event loop. Callback state
// must outlive the caller if the test times out before the UI thread runs.
std::atomic<Window> probeWindow{};
std::atomic<bool> lookupPending{};
// On a private X server without a window manager, SDL's mapped client
// window is a direct child of the root. Query the probe PID before taking
// any pixels. Reparenting desktops use the SDL lookup below.
Window DirectClient(Display* display) {
    const Atom pid = XInternAtom(display, "_NET_WM_PID", True);
    if (pid == None) return None;
    Window root{}, parent{}, *children{};
    unsigned count{};
    if (!XQueryTree(display, DefaultRootWindow(display), &root, &parent, &children, &count))
        return None;
    Window found{};
    for (unsigned i = 0; i < count && !found; ++i) {
        Atom actual{};
        int format{};
        unsigned long items{}, remaining{};
        unsigned char* data{};
        const int status = XGetWindowProperty(display, children[i], pid, 0, 1, False,
                                               XA_CARDINAL, &actual, &format, &items,
                                               &remaining, &data);
        if (status == Success && actual == XA_CARDINAL && format == 32 && items == 1 &&
            !remaining && data && *reinterpret_cast<unsigned long*>(data) ==
                                      static_cast<unsigned long>(getpid())) {
            XWindowAttributes attr{};
            if (XGetWindowAttributes(display, children[i], &attr) &&
                attr.map_state == IsViewable && attr.width == 1280 && attr.height == 720)
                found = children[i];
        }
        if (data) XFree(data);
    }
    if (children) XFree(children);
    return found;
}
Window ProbeWindow() {
    const Window current = probeWindow.load(std::memory_order_acquire);
    if (current || lookupPending.exchange(true)) return current;
    static const Uint32 wake = SDL_RegisterEvents(1);
    if (!wake || !SDL_RunOnMainThread([](void*) {
        int count{};
        auto list = SDL_GetWindows(&count);
        for (int i = 0; i < count; ++i) {
            auto props = SDL_GetWindowProperties(list[i]);
            auto id = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
            if (id && !(SDL_GetWindowFlags(list[i]) & SDL_WINDOW_HIDDEN)) {
                probeWindow.store(static_cast<Window>(id), std::memory_order_release);
                break;
            }
        }
        SDL_free(list);
        lookupPending.store(false);
    }, nullptr, false)) throw std::runtime_error(SDL_GetError());
    SDL_Event event{};
    event.type = wake;
    if (!SDL_PushEvent(&event)) throw std::runtime_error(SDL_GetError());
    return probeWindow.load(std::memory_order_acquire);
}
int Sample(Display* display, Window w, int y) {
    auto image = XGetImage(display, w, 320, y, 1, 1, AllPlanes, ZPixmap);
    if (!image) throw std::runtime_error("Cannot read probe surface");
    const auto pixel = XGetPixel(image, 0, 0);
    XDestroyImage(image);
    return ((pixel & 255) + ((pixel >> 8) & 255) + ((pixel >> 16) & 255)) / 3;
}
}

void VerifyX11Scanout(bool reversed) {
    std::unique_ptr<Display, decltype(&XCloseDisplay)> conn(XOpenDisplay(nullptr), XCloseDisplay);
    if (!conn) throw std::runtime_error("Missing X11 connection");
    auto display = conn.get();
    // The private test harness explicitly requests this path. Keep normal
    // desktop checks limited to the SDL window list in the probe process.
    const char* isolated = std::getenv("ESTACADO_TEST_PRIVATE_X11");
    const bool direct = isolated && isolated[0] == '1' && !isolated[1];
    probeWindow.store(0);
    int top = -1, bottom = -1;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    do {
        const auto window = direct ? DirectClient(display) : ProbeWindow();
        XWindowAttributes attr{};
        if (window && XGetWindowAttributes(display, window, &attr) &&
            attr.map_state == IsViewable && attr.width == 1280 && attr.height == 720) {
            top = Sample(display, window, 180);
            bottom = Sample(display, window, 540);
            const int dark = reversed ? bottom : top, bright = reversed ? top : bottom;
            if (dark >= 28 && dark <= 36 && bright >= 204 && bright <= 212) {
                std::printf("Guest swap scanout verified top=%d bottom=%d\n", top, bottom);
                return;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    } while (std::chrono::steady_clock::now() < end);
    std::fprintf(stderr, "Scanout samples top=%d bottom=%d direct=%d pending=%d window=%lu\n",
                 top, bottom, int(direct), int(lookupPending.load()), probeWindow.load());
    throw std::runtime_error("Expected two-tone Vulkan swap in probe window");
}
