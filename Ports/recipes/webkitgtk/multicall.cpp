// webkit-multicall: MiniBrowser and WebKit's two helper processes in one
// program (recipes/webkitgtk, patches/2).  Everything here is linked
// statically, so each of the three would hold nearly all of WebKit; as
// one program a single copy (in RAM, !UnixGUI's launcher) serves them.
// The browser sets WEBKIT_MULTICALL to this program's path; the process
// launcher runs it with WEBKIT_PROCESS_KIND set to the process wanted.
#include <cstdlib>
#include <cstring>

namespace WebKit {
int WebProcessMain(int, char**);
int NetworkProcessMain(int, char**);
}
extern "C" int minibrowser_main(int, char**);

int main(int argc, char** argv)
{
    if (const char* kind = getenv("WEBKIT_PROCESS_KIND")) {
        bool web = !strcmp(kind, "WebProcess"), network = !strcmp(kind, "NetworkProcess");
        unsetenv("WEBKIT_PROCESS_KIND");
        if (web)
            return WebKit::WebProcessMain(argc, argv);
        if (network)
            return WebKit::NetworkProcessMain(argc, argv);
        return 127;
    }
    return minibrowser_main(argc, argv);
}
