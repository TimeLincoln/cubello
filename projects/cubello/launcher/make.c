// make.c: from the player's WAD to the game (make.h). In order: the WAD is unpacked (kit/bin/dtk) and checked, its program
// unpacked (LZ11) and translated to C++ (kit/bin/translator), that compiled (kit/cc) and linked with the port's own parts,
// which the package has ready (kit/native). Nothing of the game is in the package.
//   home/game   the WAD's files       home/bin   the program       home/make   while it is being made
#include "make.h"

#include <stdarg.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EXE ".exe"
#define TARGET "x86_64-w64-windows-gnu"
#else
#include <sys/resource.h>
#define EXE ""
#define TARGET "x86_64-linux-gnu"
#endif

#define TITLE "0001000157505245"
static const char program_sha1[] = "b120d718780f8cf2e767df52dc62bbb9ee21c88e"; // 00000001.app
static const char dol_sha1[] = "a9fc074b0b055c4caad1c36d72ffe58e57e435ca";     // main.dol

char kit[FOLDER_MAX], home[FOLDER_MAX];
static char make[FOLDER_MAX + 8];
static SDL_Thread *thread;
static SDL_Mutex *lock;
static SDL_AtomicInt stop, state;
static int percent_now;
static char said_now[256], source[PATH_SIZE];

static bool say(int percent, const char *format, ...) // false: the maker has been stopped
{
    va_list a;
    va_start(a, format);
    SDL_LockMutex(lock);
    percent_now = percent;
    SDL_vsnprintf(said_now, sizeof said_now, format, a);
    SDL_UnlockMutex(lock);
    va_end(a);
    return !SDL_GetAtomicInt(&stop);
}
static bool fail(const char *format, ...)
{
    va_list a;
    va_start(a, format);
    SDL_LockMutex(lock);
    SDL_vsnprintf(said_now, sizeof said_now, format, a);
    SDL_UnlockMutex(lock);
    va_end(a);
    return false;
}

// ---- files

static void sha1(const Uint8 *data, size_t size, char out[41])
{
    Uint32 h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}, w[80];
    for (size_t at = 0, end = (size + 8) / 64 * 64 + 64; at < end; at += 64) {
        Uint8 block[64] = {0};
        if (at < size)
            SDL_memcpy(block, data + at, size - at < 64 ? size - at : 64);
        if (at <= size && size - at < 64)
            block[size - at] = 0x80;
        if (at + 64 == end)
            for (int i = 0; i < 8; i++)
                block[56 + i] = (Uint8)((Uint64)size * 8 >> (56 - 8 * i));
        for (int i = 0; i < 16; i++)
            w[i] = (Uint32)block[i * 4] << 24 | block[i * 4 + 1] << 16 | block[i * 4 + 2] << 8 | block[i * 4 + 3];
#define ROL(x, n) ((x) << (n) | (x) >> (32 - (n)))
        for (int i = 16; i < 80; i++)
            w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        Uint32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            Uint32 f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
            static const Uint32 k[4] = {0x5A827999, 0x6ED9EBA1, 0x8F1BBCDC, 0xCA62C1D6};
            Uint32 t = ROL(a, 5) + f + e + k[i / 20] + w[i];
            e = d, d = c, c = ROL(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    for (int i = 0; i < 5; i++)
        SDL_snprintf(out + i * 8, 9, "%08x", h[i]);
}

static Uint32 be32(const Uint8 *p) { return (Uint32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static SDL_EnumerationResult SDLCALL remove_one(void *unused, const char *folder, const char *name)
{
    char p[PATH_SIZE];
    SDL_PathInfo info;
    SDL_snprintf(p, sizeof p, "%s%s", folder, name);
    // A link is removed, not followed: SDL_RemovePath takes a link, and fails on a folder that holds something.
    if (!SDL_RemovePath(p) && SDL_GetPathInfo(p, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
        SDL_EnumerateDirectory(p, remove_one, unused);
        SDL_RemovePath(p);
    }
    return SDL_ENUM_CONTINUE;
}
static void remove_tree(const char *folder) // only ever the maker's own folders
{
    SDL_EnumerateDirectory(folder, remove_one, NULL);
    SDL_RemovePath(folder);
}

static const char *copy_to;
static SDL_EnumerationResult SDLCALL copy_one(void *from, const char *folder, const char *name)
{
    char in[PATH_SIZE], out[PATH_SIZE];
    SDL_PathInfo info;
    SDL_snprintf(in, sizeof in, "%s%s", folder, name);
    SDL_snprintf(out, sizeof out, "%s%s", copy_to, in + SDL_strlen(from));
    if (!SDL_GetPathInfo(in, &info))
        return SDL_ENUM_FAILURE;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        return SDL_CreateDirectory(out) && SDL_EnumerateDirectory(in, copy_one, from) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
    return SDL_CopyFile(in, out) ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}
static bool copy_tree(const char *from, const char *to)
{
    copy_to = to;
    return (SDL_CreateDirectory(to) && SDL_EnumerateDirectory(from, copy_one, (void *)from)) ||
           fail("Could not write to the game's folder: %s", SDL_GetError());
}

// ---- the WAD

static Uint64 up64(Uint64 n) { return (n + 63) & ~(Uint64)63; }

bool wad_check(const char *file, char *why, size_t size)
{
    Uint8 head[0x20], tmd[0x1E4 + 36 * 2];
    SDL_IOStream *f = SDL_IOFromFile(file, "rb");
    const char *problem = NULL;
    char hash[41];
    if (!f)
        problem = "This file cannot be opened.";
    else if (SDL_ReadIO(f, head, sizeof head) != sizeof head || be32(head) != 0x20 || SDL_memcmp(head + 4, "Is\0\0", 4))
        problem = "This file is not a WAD.";
    else {
        Uint64 at = 64 + up64(be32(head + 8)) + up64(be32(head + 12)) + up64(be32(head + 16));
        if (SDL_SeekIO(f, (Sint64)at, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(f, tmd, sizeof tmd) != sizeof tmd)
            problem = "This WAD is cut short.";
        else if (SDL_memcmp(tmd + 0x18C, "\0\1\0\1WPR", 7))
            problem = "This WAD is another game.";
        else if (tmd[0x193] != 'E')
            problem = "This is Cubello from another region. The USA version is needed.";
        else {
            for (int i = 0; i < 20; i++)
                SDL_snprintf(hash + i * 2, 3, "%02x", tmd[0x1E4 + 36 + 16 + i]);
            if (SDL_strcmp(hash, program_sha1))
                problem = "This WAD holds a changed or another version of Cubello.";
            else if (SDL_GetIOSize(f) < (Sint64)(at + up64(be32(head + 20)) + be32(head + 24)))
                problem = "This WAD is cut short.";
        }
    }
    if (f)
        SDL_CloseIO(f);
    if (problem)
        SDL_strlcpy(why, problem, size);
    return !problem;
}

bool wad_find(const char *folder, char *file, size_t size, char *why, size_t why_size)
{
    int count = 0;
    bool found = false;
    char **names = SDL_GlobDirectory(folder, "*.wad", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; names && i < count && !found; i++) {
        if (SDL_strpbrk(names[i], "/\\")) // beside the program, not in folders there
            continue;
        SDL_snprintf(file, size, "%s/%s", folder, names[i]);
        found = wad_check(file, why, why_size);
    }
    SDL_free(names);
    if (!found)
        file[0] = 0;
    return found;
}

static bool game_whole(const char *folder) // each file against the title's own list of checksums
{
    char p[PATH_SIZE], is[41], want[41];
    size_t tmd_size, size;
    SDL_snprintf(p, sizeof p, "%s/" TITLE ".tmd", folder);
    Uint8 *tmd = SDL_LoadFile(p, &tmd_size);
    bool good = tmd && tmd_size >= 0x1E4;
    int count = good ? tmd[0x1DE] << 8 | tmd[0x1DF] : 0;
    good = good && count >= 2 && tmd_size >= 0x1E4 + 36 * (size_t)count;
    for (int i = 0; good && i < count; i++) {
        const Uint8 *c = tmd + 0x1E4 + 36 * i;
        SDL_snprintf(p, sizeof p, "%s/%08x.app", folder, (unsigned)be32(c));
        Uint8 *data = SDL_LoadFile(p, &size);
        Uint64 length = (Uint64)be32(c + 8) << 32 | be32(c + 12);
        good = data && size >= length;
        if (good) {
            sha1(data, (size_t)length, is);
            for (int j = 0; j < 20; j++)
                SDL_snprintf(want + j * 2, 3, "%02x", c[16 + j]);
            good = !SDL_strcmp(is, want) && (i != 1 || !SDL_strcmp(is, program_sha1));
        }
        SDL_free(data);
    }
    SDL_free(tmd);
    return good;
}
bool data_whole(void)
{
    char p[PATH_SIZE];
    SDL_snprintf(p, sizeof p, "%s/game", home);
    return game_whole(p);
}

static bool unpack_program(void) // game/00000001.app (LZ11) to make/game/main.dol
{
    char p[PATH_SIZE], hash[41] = "";
    size_t size, n = 0;
    SDL_snprintf(p, sizeof p, "%s/game/00000001.app", home);
    Uint8 *in = SDL_LoadFile(p, &size), *out = NULL;
    if (in && size > 8 && in[0] == 0x11) {
        const Uint8 *s = in + 4, *end = in + size;
        size_t length = in[1] | in[2] << 8 | in[3] << 16;
        if (!length)
            length = s[0] | s[1] << 8 | s[2] << 16 | (size_t)s[3] << 24, s += 4;
        out = length < 64 << 20 ? SDL_malloc(length) : NULL;
        while (out && n < length && s < end) {
            for (int flags = *s++, bit = 0x80; bit && n < length && s < end; bit >>= 1) {
                if (!(flags & bit)) {
                    out[n++] = *s++;
                    continue;
                }
                int kind = s[0] >> 4, need = kind == 0 ? 3 : kind == 1 ? 4 : 2;
                if (end - s < need)
                    break;
                size_t run = kind == 0   ? (size_t)(((s[0] & 15) << 4 | s[1] >> 4) + 0x11)
                             : kind == 1 ? (size_t)(((s[0] & 15) << 12 | s[1] << 4 | s[2] >> 4) + 0x111)
                                         : (size_t)kind + 1;
                size_t back = (size_t)((s[need - 2] & 15) << 8 | s[need - 1]) + 1;
                s += need;
                if (back > n)
                    break;
                for (; run && n < length; run--, n++)
                    out[n] = out[n - back];
            }
        }
        if (out && n == length)
            sha1(out, n, hash);
    }
    bool good = !SDL_strcmp(hash, dol_sha1);
    if (!good)
        fail("The game's program could not be unpacked.");
    SDL_snprintf(p, sizeof p, "%s/game", make);
    if (good) {
        good = SDL_CreateDirectory(p);
        SDL_strlcat(p, "/main.dol", sizeof p);
        good = (good && SDL_SaveFile(p, out, n)) || fail("Could not write to the game's folder: %s", SDL_GetError());
    }
    SDL_free(in);
    SDL_free(out);
    return good;
}

// ---- programs

enum { JOBS = 32, ARGS = 64 };
typedef struct {
    SDL_Process *process;
    SDL_IOStream *log;
    char log_file[PATH_SIZE];
#ifdef _WIN32
    HANDLE handle; // SDL does not tell how a program without a console window ended
#endif
} Job;

static bool job_start(Job *j, int number, const char *folder, const char **args)
{
    SDL_snprintf(j->log_file, sizeof j->log_file, "%s/log-%d.txt", make, number);
    j->process = NULL;
    j->log = SDL_IOFromFile(j->log_file, "wb");
    if (!j->log)
        return fail("Could not write to the game's folder: %s", SDL_GetError());
    SDL_Environment *env = SDL_CreateEnvironment(true);
#ifndef _WIN32
    char libraries[PATH_SIZE];
    SDL_snprintf(libraries, sizeof libraries, "%s/cc/lib", kit);
    SDL_SetEnvironmentVariable(env, "LD_LIBRARY_PATH", libraries, true);
#endif
    SDL_SetEnvironmentVariable(env, "DOTNET_BUNDLE_EXTRACT_BASE_DIR", make, true);
    SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
    SDL_SetStringProperty(p, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, folder);
    SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT);
    SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, j->log);
    SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
#ifdef _WIN32
    SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true); // no console window
#endif
    j->process = SDL_CreateProcessWithProperties(p);
#ifdef _WIN32
    j->handle = j->process ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)SDL_GetNumberProperty(SDL_GetProcessProperties(j->process), SDL_PROP_PROCESS_PID_NUMBER, 0)) : NULL;
#endif
    SDL_DestroyProperties(p);
    SDL_DestroyEnvironment(env);
    if (!j->process) {
        SDL_CloseIO(j->log);
        return fail("%s could not be started: %s", args[0] + SDL_strlen(kit), SDL_GetError());
    }
    return true;
}
static bool job_ended(Job *j, bool *good) // good is left alone if it went well
{
    int code = 0;
    if (!SDL_WaitProcess(j->process, false, &code))
        return false;
#ifdef _WIN32
    DWORD ended = 1;
    GetExitCodeProcess(j->handle, &ended);
    CloseHandle(j->handle);
    code = (int)ended;
#endif
    SDL_DestroyProcess(j->process);
    j->process = NULL;
    SDL_CloseIO(j->log);
    if (code == 0)
        SDL_RemovePath(j->log_file);
    else if (*good) { // what it said is kept
        char p[PATH_SIZE];
        *good = false;
        if (SDL_GetAtomicInt(&stop))
            return true;
        SDL_snprintf(p, sizeof p, "%s/make-error.txt", home);
        SDL_CopyFile(j->log_file, p);
        fail("A step failed (%d). See make-error.txt in the game's folder.", code);
    }
    return true;
}

// Runs count programs, `jobs` at a time; args(i, list, text) writes the i-th one's arguments.
typedef void Args(int i, const char **args, char text[4][PATH_SIZE]);
static bool run(Args *args, int count, int jobs, const char *folder, int from, int to, const char *what)
{
    static Job job[JOBS];
    static char text[4][PATH_SIZE];
    bool good = true;
    int next = 0, running = 0, done = 0;
    SDL_zeroa(job);
    while (running || (good && next < count)) {
        bool go = say(from + (to - from) * done / count, count > 1 ? "%s %d/%d" : "%s", what, done, count);
        for (int i = 0; i < jobs; i++) {
            if (!job[i].process && good && go && next < count) {
                const char *list[ARGS] = {0};
                args(next, list, text);
                good = job_start(&job[i], next++, folder, list);
                running += good;
            } else if (job[i].process) {
                if (!go || !good)
                    SDL_KillProcess(job[i].process, true);
                if (job_ended(&job[i], &good))
                    running--, done++;
            }
        }
        if (!go && !running)
            return false;
        SDL_Delay(15);
    }
    return good;
}

static void dtk_args(int i, const char **a, char t[4][PATH_SIZE])
{
    (void)i;
    SDL_snprintf(t[0], PATH_SIZE, "%s/bin/dtk" EXE, kit);
    const char *list[] = {t[0], "wad", "extract", "source.wad", "-o", "wad"}; // it loses a path's drive letter: none is given
    SDL_memcpy(a, list, sizeof list);
}
static void translate_args(int step, const char **a, char t[4][PATH_SIZE])
{
    SDL_snprintf(t[0], PATH_SIZE, "%s/bin/translator" EXE, kit);
#define RECIPE "--project", "projects/cubello/recomp.yml"
    const char *code[] = {t[0], "translate-recursive", "0x8000403C", RECIPE, "--outdir", "generated/functions", "--output-metadata",
                          "generated/base_translation_output.json", "--production-source-bundle", "generated/base_translation_sources.bin",
                          "--no-function-files", "--prune-stale"};
    const char *data[] = {t[0], "generate-data-init", RECIPE};
    const char *shards[] = {t[0], "emit-build-shards", RECIPE, "--base-metadata", "generated/base_translation_output.json",
                            "--base-functions-dir", "generated/functions", "--native-source-dir", "runtime/src", "--out", "generated/build_shards"};
    if (step == 0)
        SDL_memcpy(a, code, sizeof code);
    else if (step == 1)
        SDL_memcpy(a, data, sizeof data);
    else
        SDL_memcpy(a, shards, sizeof shards);
}
static int clang(const char **a, char t[4][PATH_SIZE]) // the arguments all its uses share; kit/cc.txt has the port's
{
    SDL_snprintf(t[0], PATH_SIZE, "%s/cc/bin/clang++" EXE, kit);
    SDL_snprintf(t[1], PATH_SIZE, "--sysroot=%s/cc/sysroot", kit);
    a[0] = t[0], a[1] = "--target=" TARGET, a[2] = t[1];
    return 3;
}

typedef struct {
    char *file;
    Uint64 size;
} Source;
static Source *sources;
static int source_count;
static const char *object(int i, char *out) // beside make/port: make/o/N.o
{
    SDL_snprintf(out, PATH_SIZE, "../o/%d.o", i);
    return out;
}
static void compile_args(int i, const char **a, char t[4][PATH_SIZE])
{
    int n = clang(a, t);
    SDL_snprintf(t[2], PATH_SIZE, "@%s/cc.txt", kit);
    a[n++] = t[2];
    if (i < 0) { // the shared headers, read once
        const char *list[] = {"-x", "c++-header", "runtime/include/mkw_pch.h", "-o", "../o/port.pch"};
        SDL_memcpy(a + n, list, sizeof list);
        return;
    }
    const char *file = sources[i].file;
    if (file[SDL_strlen(file) - 1] != 'S')
        a[n++] = "-include-pch", a[n++] = "../o/port.pch";
    a[n++] = "-c", a[n++] = file, a[n++] = "-o", a[n++] = object(i, t[3]);
}
static void headers_args(int i, const char **a, char t[4][PATH_SIZE]) { (void)i, compile_args(-1, a, t); }
static void link_args(int i, const char **a, char t[4][PATH_SIZE])
{
    (void)i;
    int n = clang(a, t);
    SDL_snprintf(t[2], PATH_SIZE, "@%s/link.txt", make);
    SDL_snprintf(t[3], PATH_SIZE, "@%s/link.txt", kit);
    a[n++] = t[2], a[n++] = t[3];
}

static int SDLCALL larger(const void *a, const void *b)
{
    Uint64 x = ((const Source *)a)->size, y = ((const Source *)b)->size;
    return x < y ? 1 : x > y ? -1 : 0;
}
static bool find_sources(void)
{
    static const char *const folders[] = {"generated", "generated/build_shards/base_common", "generated/build_shards/base_dispatch",
                                          "generated/build_shards/base_registration"};
    char p[PATH_SIZE];
    sources = NULL, source_count = 0;
    for (int f = 0; f < 4; f++) {
        int count = 0;
        SDL_snprintf(p, sizeof p, "%s/port/%s", make, folders[f]);
        char **names = SDL_GlobDirectory(p, "*", 0, &count);
        sources = SDL_realloc(sources, sizeof *sources * (size_t)(source_count + count + 1));
        for (int i = 0; names && i < count; i++) {
            const char *dot = SDL_strrchr(names[i], '.');
            SDL_PathInfo info;
            if (SDL_strpbrk(names[i], "/\\") || !dot || (SDL_strcmp(dot, ".cpp") && SDL_strcmp(dot, ".S")))
                continue;
            SDL_snprintf(p, sizeof p, "%s/port/%s/%s", make, folders[f], names[i]);
            SDL_GetPathInfo(p, &info);
            SDL_asprintf(&sources[source_count].file, "%s/%s", folders[f], names[i]);
            sources[source_count++].size = info.size;
        }
        SDL_free(names);
    }
    SDL_qsort(sources, (size_t)source_count, sizeof *sources, larger); // the longest first: they end together
    return source_count > 20 || fail("The translated game is not complete.");
}
static bool write_link_file(void) // the output and the game's objects; kit/link.txt has the rest
{
    char p[PATH_SIZE];
    SDL_snprintf(p, sizeof p, "%s/link.txt", make);
    SDL_IOStream *f = SDL_IOFromFile(p, "wb");
    if (!f)
        return fail("Could not write to the game's folder: %s", SDL_GetError());
    SDL_strlcpy(p, make, sizeof p);
    for (char *s = p; *s; s++) // a response file takes \ as an escape
        if (*s == '\\')
            *s = '/';
    SDL_IOprintf(f, "-o \"%s/bin/cubello" EXE "\"\n", p);
    for (int i = 0; i < source_count; i++)
        SDL_IOprintf(f, "\"%s/o/%d.o\"\n", p, i);
    return SDL_CloseIO(f) || fail("Could not write to the game's folder: %s", SDL_GetError());
}

static bool in(const char *folder, const char *name, char *out)
{
    SDL_snprintf(out, PATH_SIZE, "%s/%s", folder, name);
    return true;
}
static bool make_game(void)
{
    char a[PATH_SIZE], b[PATH_SIZE], port[PATH_SIZE], native[PATH_SIZE];
    int jobs = SDL_min(SDL_min(SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM() / 1024), JOBS);
    jobs = SDL_max(jobs, 1);
    SDL_snprintf(make, sizeof make, "%s/make", home);
    in(home, "make-error.txt", a), SDL_RemovePath(a);
    remove_tree(make);
    if (!SDL_CreateDirectory(make))
        return fail("Could not write to the game's folder: %s", SDL_GetError());

    if (source[0]) {
        in(make, "source.wad", a);
        if (!SDL_CopyFile(source, a))
            return fail("The WAD could not be copied: %s", SDL_GetError());
        if (!run(dtk_args, 1, 1, make, 0, 2, "Unpacking the WAD"))
            return false;
        in(make, "wad", a), in(home, "game", b);
        if (!game_whole(a))
            return fail("The WAD is damaged: its files do not match their checksums.");
        if (!data_whole() && !copy_tree(a, b))
            return false;
    }
    if (!say(2, "Unpacking the program") || !unpack_program())
        return false;
    in(kit, "port", a), in(make, "port", port);
    if (!copy_tree(a, port))
        return false;
    static const struct { int to; const char *what; } steps[] = {{14, "Translating the game's code"}, {16, "Reading the game's data"}, {20, "Sorting the code"}};
    for (int i = 0, from = 3; i < 3; from = steps[i++].to) {
        static char text[4][PATH_SIZE];
        const char *list[ARGS] = {0};
        Job job = {0};
        bool good = say(from, "%s", steps[i].what);
        translate_args(i, list, text);
        if (!good || !job_start(&job, i, port, list))
            return false;
        while (!job_ended(&job, &good)) {
            if (SDL_GetAtomicInt(&stop))
                SDL_KillProcess(job.process, true);
            SDL_Delay(15);
        }
        if (!good || SDL_GetAtomicInt(&stop))
            return false;
    }
    in(make, "o", a), in(make, "bin", b), in(kit, "native", native);
    if (!SDL_CreateDirectory(a) || !SDL_CreateDirectory(b))
        return fail("Could not write to the game's folder: %s", SDL_GetError());
    if (!find_sources() || !run(headers_args, 1, 1, port, 20, 22, "Compiling") ||
        !run(compile_args, source_count, jobs, port, 22, 96, "Compiling") || !write_link_file() ||
        !run(link_args, 1, 1, native, 96, 98, "Putting it together"))
        return false;
    if (!say(98, "Finishing"))
        return false;
    in(kit, "files", a), in(make, "bin", b);
    if (!copy_tree(a, b))
        return false;
    in(home, "bin", a);
    remove_tree(a);
    if (!SDL_RenamePath(b, a))
        return fail("Could not write to the game's folder: %s", SDL_GetError());
    return say(100, "Done");
}

static int SDLCALL make_thread(void *unused)
{
    (void)unused;
#ifndef _WIN32
    setpriority(PRIO_PROCESS, 0, 10); // this thread, and so its programs
#endif
    bool good = make_game();
    for (int i = 0; i < source_count; i++)
        SDL_free(sources[i].file);
    SDL_free(sources);
    sources = NULL, source_count = 0;
    remove_tree(make);
    SDL_SetAtomicInt(&state, good ? MAKE_DONE : MAKE_FAILED);
    return 0;
}
void make_start(const char *wad)
{
    if (!lock)
        lock = SDL_CreateMutex();
    SDL_strlcpy(source, wad, sizeof source);
    SDL_SetAtomicInt(&stop, 0);
    SDL_SetAtomicInt(&state, MAKE_BUSY);
    thread = SDL_CreateThread(make_thread, "make", NULL);
    if (!thread)
        fail("%s", SDL_GetError()), SDL_SetAtomicInt(&state, MAKE_FAILED);
}
int make_state(int *percent, char *said, size_t size)
{
    SDL_LockMutex(lock);
    *percent = percent_now;
    SDL_strlcpy(said, said_now, size);
    SDL_UnlockMutex(lock);
    int now = SDL_GetAtomicInt(&state);
    if (now != MAKE_BUSY && thread)
        SDL_WaitThread(thread, NULL), thread = NULL;
    return now;
}
void make_stop(void)
{
    SDL_SetAtomicInt(&stop, 1);
    if (thread)
        SDL_WaitThread(thread, NULL), thread = NULL;
}
