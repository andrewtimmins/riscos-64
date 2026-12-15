# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# mkgl.py <mesa source> <this directory> <out directory>: the C sources of
# libGL.so.1, libOpenGL.so.0 and libGLX.so.0 for Linux programs, on Mesa's
# EGL (recipes/mesa).  Mesa makes libGL only with GLX, and the libOpenGL
# and libGL most programs get on Linux are glvnd's, whose GL entry points
# reach a vendor only through glvnd's own libEGL or libGLX.  Here a GL
# entry point jumps through Mesa's dispatch table (_mesa_glapi_tls_Dispatch
# in libgallium, set by Mesa's eglMakeCurrent), as Mesa's libGLESv2 does,
# so a program that takes its context from EGL (SDL on Wayland) and links
# libGL.so.1 for the GL functions draws.  Each function's slot is the one
# Mesa's own generator gives it (src/mapi/new/genCommon.py, which this
# imports from the release); a function Mesa has no slot for, and the
# names in gl-extra-names, is a no-op returning 0.  GLX (glx-names) is a
# stub: glXQueryExtension, glXChooseVisual and the rest return 0 (False,
# NULL), so a program that asks for GLX finds none and can fall back;
# glXGetProcAddress and glXGetProcAddressARB give a stub's address for a
# GLX name and eglGetProcAddress's answer for any other.
#
# Writes gl_entries.h (every GL function: dispatching or no-op),
# opengl_entries.h (OpenGL 1.0 to 4.6, libOpenGL.so.0's set), glx_stubs.c
# and libgl.c, libopengl.c.
import os
import sys
import xml.etree.ElementTree as etree

mesa, here, out = sys.argv[1:4]
sys.path.insert(0, os.path.join(mesa, "src", "mapi", "new"))
sys.path.insert(0, os.path.join(mesa, "src", "mapi", "glapi", "gen"))
import genCommon  # noqa: E402
import static_data  # noqa: E402

root = etree.parse(os.path.join(mesa, "src", "mapi", "glapi", "registry", "gl.xml")).getroot()
functions = genCommon.getFunctionsFromRoots([root])


# Mesa's own API description names each alias (<function name="TextureBarrier"
# alias="TextureBarrierNV"/>): an alias shares its target's slot.
alias = {}
gen = os.path.join(mesa, "src", "mapi", "glapi", "gen")
for x in sorted(os.listdir(gen)):
    if x.endswith(".xml"):
        try:
            for e in etree.parse(os.path.join(gen, x)).getroot().iter("function"):
                if e.get("alias"):
                    alias[e.get("name")] = e.get("alias")
        except etree.ParseError:
            pass  # gl_API.xml's includes (entities) are read on their own


def slot(name):
    """Mesa's dispatch slot for gl<name>, as genCommon gives it, or None."""
    n, o = name[2:], static_data.offsets
    if n in o:
        return o[n]
    a, seen = n, set()
    while a in alias and a not in seen:
        seen.add(a)
        a = alias[a]
        if a in o:
            return o[a]
    if not n.endswith("ARB") and n + "ARB" in o:
        return o[n + "ARB"]
    if not n.endswith("EXT") and n + "EXT" in o:
        return o[n + "EXT"]
    return None


def names(path):
    with open(os.path.join(here, path)) as f:
        return [l.strip() for l in f if l.strip() and not l.startswith("#")]


def entry(f, s):
    ret = "return " if f.hasReturn() else ""
    if s is None:
        body = "   return (%s) 0;\n" % f.rt if f.hasReturn() else ""
        return "PUBLIC %s GLAPIENTRY %s(%s)\n{\n%s}\n\n" % (f.rt, f.name, f.decArgs, body)
    return ("PUBLIC %s GLAPIENTRY %s(%s)\n{\n"
            "   const _glapi_proc *_tbl = (const _glapi_proc *) _mesa_glapi_tls_Dispatch;\n"
            "   %s((%s (GLAPIENTRY *)(%s)) _tbl[%d])(%s);\n}\n\n"
            % (f.rt, f.name, f.decArgs, ret, f.rt, f.decArgs, s, f.callArgs))


HEAD = ("/* Made by recipes/mesa/gl/mkgl.py from Mesa's gl.xml.  Do not edit. */\n"
        "#include \"util/glheader.h\"\n"
        "typedef void (*_glapi_proc)(void);\n"
        "extern __thread struct _glapi_table *_mesa_glapi_tls_Dispatch;\n"
        "#define PUBLIC __attribute__((visibility(\"default\")))\n\n")

opengl = genCommon.getExportNamesFromRoots("opengl", [root])
# libOpenGL.so.0 is OpenGL 4.6 too (glvnd's); genCommon's "opengl" stops at 4.5.
for feat in root.findall("feature"):
    if feat.get("name") == "GL_VERSION_4_6":
        for c in feat.findall("require/command"):
            opengl.add(c.get("name"))

with open(os.path.join(out, "gl_entries.h"), "w") as g, open(os.path.join(out, "opengl_entries.h"), "w") as o:
    g.write(HEAD)
    o.write(HEAD)
    known = set()
    noslot = 0
    for f in functions:
        s = slot(f.name)
        noslot += s is None
        known.add(f.name)
        g.write(entry(f, s))
        if f.name in opengl:
            if s is None:
                sys.exit("mkgl: OpenGL's %s has no slot in Mesa's dispatch table" % f.name)
            o.write(entry(f, s))
    for n in names("gl-extra-names"):
        if n not in known:
            g.write("PUBLIC long %s(void);\nPUBLIC long %s(void) { return 0; }\n\n" % (n, n))
    print("mkgl: %d GL functions (%d no-op), %d in OpenGL" % (len(functions), noslot, len(opengl)))

glx = names("glx-names")
with open(os.path.join(out, "glx_stubs.c"), "w") as x:
    x.write("/* Made by recipes/mesa/gl/mkgl.py.  Do not edit.  GLX, which needs an\n"
            " * X server: every function a stub returning 0 (False, NULL). */\n"
            "#include <string.h>\n"
            "extern void (*eglGetProcAddress(const char *name))(void);\n"
            "#define PUBLIC __attribute__((visibility(\"default\")))\n\n")
    stubs = [n for n in glx if n not in ("glXGetProcAddress", "glXGetProcAddressARB")]
    for n in stubs:
        x.write("PUBLIC long %s(void);\nPUBLIC long %s(void) { return 0; }\n" % (n, n))
    x.write("\nstatic const struct { const char *name; void *fn; } glx[] = {\n")
    for n in sorted(stubs):
        x.write("   { \"%s\", (void *) %s },\n" % (n, n))
    x.write("};\n\n"
            "PUBLIC void (*glXGetProcAddressARB(const unsigned char *name))(void)\n{\n"
            "   const char *n = (const char *) name;\n"
            "   if (!n) return NULL;\n"
            "   if (strncmp(n, \"glX\", 3) == 0) {\n"
            "      size_t lo = 0, hi = sizeof glx / sizeof glx[0];\n"
            "      while (lo < hi) {\n"
            "         size_t m = (lo + hi) / 2;\n"
            "         int c = strcmp(n, glx[m].name);\n"
            "         if (c == 0) return (void (*)(void)) glx[m].fn;\n"
            "         if (c < 0) hi = m; else lo = m + 1;\n"
            "      }\n"
            "      if (strcmp(n, \"glXGetProcAddress\") == 0 || strcmp(n, \"glXGetProcAddressARB\") == 0)\n"
            "         return (void (*)(void)) glXGetProcAddressARB;\n"
            "      return NULL;\n"
            "   }\n"
            "   return (void (*)(void)) eglGetProcAddress(n);\n}\n\n"
            "PUBLIC void (*glXGetProcAddress(const unsigned char *name))(void)\n{\n"
            "   return glXGetProcAddressARB(name);\n}\n")

for lib, hdr in (("libgl.c", "gl_entries.h"), ("libopengl.c", "opengl_entries.h")):
    with open(os.path.join(out, lib), "w") as c:
        c.write("/* Made by recipes/mesa/gl/mkgl.py.  Do not edit. */\n#include \"%s\"\n" % hdr)
