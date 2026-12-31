// Linux launcher for the Windows player. Build instructions in STEAM_DECK_PROTON.md.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int interactive;
static void show_error(const char *message);

static _Noreturn void fail(const char *message) {
    fprintf(stderr, "Estacado: %s\n", message);
    if (interactive) show_error(message);
    exit(1);
}

static char *join(const char *dir, const char *name) {
    char *path;
    if (asprintf(&path, "%s/%s", dir, name) < 0) fail("Out of memory");
    return path;
}

static void make_dirs(char *dir) {
    if (dir[0] != '/' || !dir[1]) fail("Use an absolute path for the data directory");
    for (char *p = dir + 1; ; ++p) {
        if (*p && *p != '/') continue;
        int end = !*p;
        *p = 0;
        struct stat st;
        if ((mkdir(dir, 0700) && errno != EEXIST) || stat(dir, &st) || !S_ISDIR(st.st_mode)) {
            perror(dir);
            fail("Cannot create the Estacado data folder. Check the drive and write permissions.");
        }
        if (end) return;
        *p = '/';
    }
}

static int regular(const char *path, int mode) {
    struct stat st;
    return !stat(path, &st) && S_ISREG(st.st_mode) && !access(path, mode);
}

static char *find_tool(const char *name) {
    const char *env = getenv("PATH");
    char *dirs = strdup(env ? env : "");
    if (!dirs) return NULL;
    for (char *d = strtok(dirs, ":"); d; d = strtok(NULL, ":")) {
        if (d[0] != '/') continue;
        char *candidate;
        if (asprintf(&candidate, "%s/%s", d, name) < 0) break;
        if (regular(candidate, X_OK)) {
            free(dirs);
            return candidate;
        }
        free(candidate);
    }
    free(dirs);
    return NULL;
}

// A desktop launch has no terminal to display stderr. Only pass fixed text
// to the dialog, never a filename, command line or shell expression.
static void show_error(const char *message) {
    const char *names[] = {"kdialog", "zenity"};
    for (size_t i = 0; i < sizeof(names)/sizeof(*names); ++i) {
        char *tool = find_tool(names[i]);
        if (!tool) continue;
        pid_t pid = fork();
        if (!pid) {
            if (!i) execl(tool, tool, "--title", "Estacado", "--error", message, (char *)NULL);
            else execl(tool, tool, "--error", "--no-markup", "--title=Estacado",
                       "--text", message, (char *)NULL);
            _exit(127);
        }
        free(tool);
        if (pid < 0) continue;
        int status;
        pid_t result;
        do { result = waitpid(pid, &status, 0); } while (result < 0 && errno == EINTR);
        if (result == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0) break;
    }
}

static void env_set(const char *key, const char *value) {
    if (setenv(key, value, 1)) fail(key);
}

int main(int argc, char **argv) {
    int check = 0, direct = 0, play = 0;
    char *runner = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            puts("Usage: ./estacado [--proton /absolute/path/to/proton] "
                 "[--check | --play]\n"
                 "Default: open settings through umu-run. --play skips settings.\n"
                 "--check checks package and runner paths only. Set ESTACADO_DATA_DIR\n"
                 "to an absolute directory to use a separate Proton environment.");
            return 0;
        } else if (!strcmp(argv[i], "--proton") && !direct && i + 1 < argc) {
            runner = argv[++i];
            direct = 1;
        } else if (play || check) fail("Use one action. See --help");
        else if (!strcmp(argv[i], "--check")) check = 1;
        else if (!strcmp(argv[i], "--play")) play = 1;
        else fail("Invalid arguments. See --help");
    }
    const char *x11 = getenv("DISPLAY"), *wayland = getenv("WAYLAND_DISPLAY");
    interactive = !check && !isatty(STDERR_FILENO) && !getenv("ESTACADO_NO_DIALOG") &&
                  ((x11 && *x11) || (wayland && *wayland));
    char path[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", path, sizeof(path));
    if (n <= 0 || (size_t)n >= sizeof(path)) fail("Cannot locate launcher");
    path[n] = 0;
    char *slash = strrchr(path, '/');
    if (!slash) fail("Cannot locate installation");
    *slash = 0;
    const char *files[] = {"TheDarkness.exe", "TheDarknessSettings.exe",
        "TheDarkness.package.toml", "TheDarkness.pc.example.toml",
        "presets/steam_deck_800p_compatibility.toml", "rexruntime.dll", "rexgpu-xenos.dll", "mspack_lzx.dll"};
    for (size_t i = 0; i < sizeof(files)/sizeof(*files); ++i) {
        char *file = join(path, files[i]);
        if (!regular(file, R_OK)) {
            fprintf(stderr, "Missing or unreadable: %s\n", file);
            fail("Extract the entire Estacado Proton package into a readable folder.");
        }
        free(file);
    }
    if (!direct) {
        runner = find_tool("umu-run");
        if (!runner) fail("Install umu-launcher (umu-run on PATH) or use --proton /path/to/proton. "
                          "On Steam Deck add TheDarknessSettings.exe to Steam and enable Proton.");
    }
    if (runner[0] != '/' || !regular(runner, X_OK)) fail("Expected an absolute executable Proton path");
    const char *home = getenv("HOME"), *xdg = getenv("XDG_DATA_HOME");
    const char *override = getenv("ESTACADO_DATA_DIR");
    if (!home || home[0] != '/') fail("Set HOME to an absolute directory");
    char *data = override ? strdup(override) :
        join(xdg && xdg[0] == '/' ? xdg : join(home, ".local/share"), "Estacado");
    if (!data || data[0] != '/' || !data[1]) fail("Invalid ESTACADO_DATA_DIR");
    char *prefix = join(data, "pfx");
    char *exe = join(path, files[play ? 0 : 1]);
    printf("Player: %s\nRunner: %s\nWine prefix: %s\n", exe, runner, prefix);
    fflush(stdout);
    if (check) return 0;
    make_dirs(data);
    if (chdir(path)) fail("Cannot open the installation directory.");
    if (direct) {
        env_set("STEAM_COMPAT_DATA_PATH", data);
        // UMU-Proton otherwise expects a running Steam client for this non-Steam title.
        env_set("UMU_ID", "umu-default");
        if (!getenv("STEAM_COMPAT_CLIENT_INSTALL_PATH"))
            env_set("STEAM_COMPAT_CLIENT_INSTALL_PATH", join(home, ".steam/steam"));
        if (unsetenv("WINEPREFIX")) fail("WINEPREFIX");
        execl(runner, runner, "run", exe, (char *)NULL);
    } else {
        env_set("WINEPREFIX", prefix);
        env_set("GAMEID", "umu-default");
        execl(runner, runner, exe, (char *)NULL);
    }
    perror(runner);
    fail("Cannot start the Proton runner. Check its installation and permissions.");
}
