// Inline the WebAssembly build for offline use. Run from the project root.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static FILE *open_file(const char *path, const char *mode) {
    FILE *f = fopen(path, mode);
    if (!f) {
        perror(path);
        exit(1);
    }
    return f;
}
static void close_file(FILE *f) {
    if (ferror(f) || fclose(f)) {
        perror("web bundle");
        exit(1);
    }
}
static void copy(FILE *out, const char *name) {
    FILE *f = open_file(name, "rb");
    char data[8192];
    size_t n;
    while ((n = fread(data, 1, sizeof data, f)))
        fwrite(data, 1, n, out);
    close_file(f);
}
static void module(void) {
    const char base[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    FILE *in = open_file("dist/hexcore.wasm", "rb"), *out = open_file("core-wasm.js", "w");
    fputs("// Generated for the offline WebAssembly client.\nconst HexModule = new "
          "WebAssembly.Module(Uint8Array.from(atob(\"",
          out);
    unsigned char b[3] = {0};
    size_t n;
    while ((n = fread(b, 1, 3, in))) {
        fputc(base[b[0] >> 2], out);
        fputc(base[(b[0] & 3) * 16 + (n > 1 ? b[1] >> 4 : 0)], out);
        fputc(n > 1 ? base[(b[1] & 15) * 4 + (n > 2 ? b[2] >> 6 : 0)] : '=', out);
        fputc(n > 2 ? base[b[2] & 63] : '=', out);
    }
    fputs("\"), c=>c.charCodeAt(0)));\n", out);
    close_file(in);
    close_file(out);
}
static int bundle(const char *path, int watch) {
    FILE *in = open_file("index.html", "r"), *out = open_file(path, "w");
    char line[16384];
    while (fgets(line, sizeof line, in)) {
        if (watch && strstr(line, "<body>")) {
            fputs("<body data-watch>\n", out);
            continue;
        }
        if (strstr(line, "<a href=\"Western-Europe-") || strstr(line, "<a href=\"preview.html\""))
            continue;
        if (strstr(line, "<link href=\"style.css\"")) {
            fputs("<style>\n", out);
            copy(out, "style.css");
            fputs("</style>\n", out);
            continue;
        }
        if (strstr(line, "</body>")) {
            fputs("<!--\n", out);
            copy(out, "LICENSE");
            fputs("\n-->\n", out);
        }
        char *p = line, *tag;
        while ((tag = strstr(p, "<script src=\""))) {
            fwrite(p, 1, (size_t)(tag - p), out);
            char *name = tag + strlen("<script src=\""), *end = strstr(name, "\"></script>");
            if (!end)
                return 1;
            *end = 0;
            fputs("<script>\n", out);
            copy(out, name);
            fputs("\n</script>", out);
            p = end + strlen("\"></script>");
        }
        fputs(p, out);
    }
    close_file(in);
    close_file(out);
    return 0;
}
int main(void) {
    module();
    return bundle("dist/HexWar-Web.html", 0) || bundle("dist/HexWar-Battles.html", 1);
}
