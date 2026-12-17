/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
/* aibench: the model speed and tool-choice test (Doc.Plans.AI 9, step 1).
 *
 *   aibench -m <model> [-t <threads>] [-c <ctx>] [-n <gen>] [-p <pp>] [-low]
 *           [-tools <tools.json> -set <toolset>] [-loop <seconds>] [-o <file>]
 *
 * Prints, one "key value" a line: the load time, prompt processing
 * (tokens/s for a -p token prompt), generation (tokens/s over -n), the
 * tool prompt's own prefix time, the time to the first token of an
 * answer once that prefix is cached, and the task's memory (OS_Process
 * 16's paged-in application space plus its OS_VM range).  With -set,
 * every question of the set (one JSON object a line: q, tool, args) is
 * asked with the tools of -tools, and the call the model makes is
 * checked against the one expected.  -loop keeps generating for that
 * long, for a temperature run.  -low runs at time-shared priority 0, as
 * AIEngine does. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <unistd.h>

#include "llama.h"

extern "C" {
#include "kernel.h"
#include "swis.h"
#include "osthread.h"
#include "aijson.h"
}

static double now_s()
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* OS_Process 16: this task's paged-in application space and OS_VM range. */
static double rss_mb()
{
  static unsigned char buf[64 * 1024];
  long need = 0;
  if (_swix(OS_Process, _INR(0, 2) | _OUT(0), 16L, buf, (long)sizeof buf, &need) != NULL) return -1;
  uint32_t hsize = *(uint32_t *)(buf + 0), csize = *(uint32_t *)(buf + 4), tsize = *(uint32_t *)(buf + 8);
  uint32_t ncpu = *(uint32_t *)(buf + 12), ntask = *(uint32_t *)(buf + 16);
  unsigned char *t = buf + hsize + ncpu * csize;
  uint32_t me = (uint32_t)getpid();
  for (uint32_t i = 0; i < ntask; i++, t += tsize) {
    if ((unsigned char *)t + tsize > buf + sizeof buf) break;
    if (*(uint32_t *)t == me) {
      uint64_t a = *(uint64_t *)(t + 40), v = *(uint64_t *)(t + 48);
      return (double)(a + v) / (1024.0 * 1024.0);
    }
  }
  return -1;
}

static std::string read_file(const char *name)
{
  std::string s;
  FILE *f = fopen(name, "rb");
  if (f == NULL) { fprintf(stderr, "aibench: cannot open %s\n", name); exit(1); }
  char b[4096];
  size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
  fclose(f);
  return s;
}

struct engine {
  llama_model *model = nullptr;
  llama_context *ctx = nullptr;
  const llama_vocab *vocab = nullptr;
  llama_sampler *smpl = nullptr;
  bool qwen3 = false;
  std::string tmpl;
};

static std::vector<llama_token> tokenize(engine &e, const std::string &s, bool first)
{
  std::vector<llama_token> t(s.size() + 16);
  int n = llama_tokenize(e.vocab, s.c_str(), (int)s.size(), t.data(), (int)t.size(), first, true);
  if (n < 0) { t.resize(-n); n = llama_tokenize(e.vocab, s.c_str(), (int)s.size(), t.data(), (int)t.size(), first, true); }
  t.resize(n);
  return t;
}

static bool decode(engine &e, std::vector<llama_token> &toks)
{
  int nb = (int)llama_n_batch(e.ctx);
  for (size_t i = 0; i < toks.size(); i += nb) {
    int n = (int)std::min<size_t>(nb, toks.size() - i);
    if (llama_decode(e.ctx, llama_batch_get_one(toks.data() + i, n)) != 0) return false;
  }
  return true;
}

static std::string piece(engine &e, llama_token t)
{
  char b[256];
  int n = llama_token_to_piece(e.vocab, t, b, sizeof b, 0, true);
  return n > 0 ? std::string(b, n) : std::string();
}

/* Generates up to max tokens; *first the seconds to the first. */
static std::string generate(engine &e, int max, double *first, int *count, const char *stop)
{
  std::string out;
  double t0 = now_s();
  *count = 0;
  for (int i = 0; i < max; i++) {
    llama_token t = llama_sampler_sample(e.smpl, e.ctx, -1);
    if (i == 0 && first) *first = now_s() - t0;
    if (llama_vocab_is_eog(e.vocab, t)) break;
    out += piece(e, t);
    (*count)++;
    if (stop && out.find(stop) != std::string::npos) break;
    if (llama_decode(e.ctx, llama_batch_get_one(&t, 1)) != 0) break;
  }
  return out;
}

static std::string apply(engine &e, std::vector<llama_chat_message> &msgs, bool add_ass)
{
  std::vector<char> b(65536);
  int n = llama_chat_apply_template(e.tmpl.empty() ? nullptr : e.tmpl.c_str(), msgs.data(), msgs.size(),
                                    add_ass, b.data(), (int)b.size());
  if (n > (int)b.size()) {
    b.resize(n + 1);
    n = llama_chat_apply_template(e.tmpl.empty() ? nullptr : e.tmpl.c_str(), msgs.data(), msgs.size(),
                                  add_ass, b.data(), (int)b.size());
  }
  return n > 0 ? std::string(b.data(), n) : std::string();
}

static bool lower_contains(const char *hay, const char *needle)
{
  std::string h(hay), n(needle);
  for (auto &c : h) c = (char)tolower((unsigned char)c);
  for (auto &c : n) c = (char)tolower((unsigned char)c);
  return h.find(n) != std::string::npos;
}

/* Does the value the model gave match the one expected (a string the
 * answer must contain, a number it must equal, or a list of either)? */
static bool value_ok(const aij_t *got, const aij_t *want)
{
  if (got == nullptr) return false;
  if (want->type == AIJ_ARRAY) {
    for (const aij_t *w = want->child; w; w = w->next)
      if (value_ok(got, w)) return true;
    return false;
  }
  char gs[256];
  if (got->type == AIJ_STRING) snprintf(gs, sizeof gs, "%s", got->str);
  else if (got->type == AIJ_NUMBER) snprintf(gs, sizeof gs, "%s", got->str);
  else if (got->type == AIJ_TRUE) snprintf(gs, sizeof gs, "true");
  else return false;
  if (want->type == AIJ_NUMBER) return atof(gs) == want->num;
  if (want->type == AIJ_STRING) return lower_contains(gs, want->str);
  return false;
}

int main(int argc, char **argv)
{
  const char *model_path = nullptr, *tools_path = nullptr, *set_path = nullptr;
  int threads = 4, n_ctx = 2048, n_gen = 64, n_pp = 128, loop = 0;
  bool low = false, fa = false, kvq = false;
  int n_batch = 512;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "-m" && i + 1 < argc) model_path = argv[++i];
    else if (a == "-t" && i + 1 < argc) threads = atoi(argv[++i]);
    else if (a == "-c" && i + 1 < argc) n_ctx = atoi(argv[++i]);
    else if (a == "-n" && i + 1 < argc) n_gen = atoi(argv[++i]);
    else if (a == "-p" && i + 1 < argc) n_pp = atoi(argv[++i]);
    else if (a == "-tools" && i + 1 < argc) tools_path = argv[++i];
    else if (a == "-set" && i + 1 < argc) set_path = argv[++i];
    else if (a == "-loop" && i + 1 < argc) loop = atoi(argv[++i]);
    else if (a == "-low") low = true;
    else if (a == "-fa") fa = true;
    else if (a == "-kvq") kvq = true;
    else if (a == "-b" && i + 1 < argc) n_batch = atoi(argv[++i]);
    else if (a == "-o" && i + 1 < argc) { freopen(argv[++i], "w", stdout); setvbuf(stdout, nullptr, _IOLBF, 0); dup2(1, 2); }
    else { fprintf(stderr, "Syntax: aibench -m <model> [-t n] [-c ctx] [-n gen] [-p pp] [-low] [-tools f -set f] [-loop s]\n"); return 1; }
  }
  if (model_path == nullptr) { fprintf(stderr, "aibench: -m <model> needed\n"); return 1; }
  if (low) osthread_set_scheduling(0, OSTHREAD_TIMESHARED, 0, -2);

  llama_log_set([](ggml_log_level lvl, const char *text, void *) {
    if (lvl >= GGML_LOG_LEVEL_WARN) fputs(text, stderr);
  }, nullptr);
  llama_backend_init();
  printf("rss_start_mb %.1f\n", rss_mb());

  engine e;
  double t0 = now_s();
  llama_model_params mp = llama_model_default_params();
  mp.load_mode = LLAMA_LOAD_MODE_NONE;
  e.model = llama_model_load_from_file(model_path, mp);
  if (!e.model) { fprintf(stderr, "aibench: cannot load %s\n", model_path); return 1; }
  llama_context_params cp = llama_context_default_params();
  cp.n_ctx = n_ctx;
  cp.n_batch = n_batch;
  cp.n_ubatch = n_batch;
  cp.flash_attn_type = fa ? LLAMA_FLASH_ATTN_TYPE_ENABLED : LLAMA_FLASH_ATTN_TYPE_DISABLED;
  if (kvq) { cp.type_k = GGML_TYPE_Q8_0; cp.type_v = GGML_TYPE_Q8_0; }
  cp.n_threads = threads;
  cp.n_threads_batch = threads;
  e.ctx = llama_init_from_model(e.model, cp);
  if (!e.ctx) { fprintf(stderr, "aibench: no context\n"); return 1; }
  e.vocab = llama_model_get_vocab(e.model);
  const char *t = llama_model_chat_template(e.model, nullptr);
  if (t) e.tmpl = t;
  char arch[64] = "";
  llama_model_meta_val_str(e.model, "general.architecture", arch, sizeof arch);
  e.qwen3 = strncmp(arch, "qwen3", 5) == 0;
  auto sp = llama_sampler_chain_default_params();
  e.smpl = llama_sampler_chain_init(sp);
  llama_sampler_chain_add(e.smpl, llama_sampler_init_greedy());
  double t_load = now_s() - t0;
  char desc[128];
  llama_model_desc(e.model, desc, sizeof desc);
  printf("ctx %d\nbatch %d\nfa %d\nkvq %d\n", n_ctx, n_batch, fa, kvq);
  printf("model %s\narch %s\nfile_mb %.1f\nparams_m %.1f\nthreads %d\nload_s %.2f\nrss_loaded_mb %.1f\n", desc, arch,
         llama_model_size(e.model) / 1048576.0, llama_model_n_params(e.model) / 1e6, threads, t_load, rss_mb());
  fflush(stdout);

  /* Prompt processing and generation speed. */
  {
    std::string text;
    while ((int)tokenize(e, text, true).size() < n_pp)
      text += "The Acorn Archimedes ran RISC OS from ROM, with a desktop that put the icon bar at the bottom of the screen. ";
    auto toks = tokenize(e, text, true);
    toks.resize(n_pp);
    llama_memory_clear(llama_get_memory(e.ctx), true);
    double a = now_s();
    decode(e, toks);
    double pp = now_s() - a;
    int count = 0;
    a = now_s();
    double first = 0;
    std::string g = generate(e, n_gen, &first, &count, nullptr);
    double tg = now_s() - a;
    printf("pp_tokens %d\npp_tps %.2f\ntg_tokens %d\ntg_tps %.2f\n", n_pp, n_pp / pp, count, count / tg);
    fflush(stdout);
  }

  if (loop > 0) {
    double end = now_s() + loop;
    int total = 0;
    double a = now_s();
    while (now_s() < end) {
      llama_memory_clear(llama_get_memory(e.ctx), true);
      auto toks = tokenize(e, "Write a long story about an oak tree.", true);
      decode(e, toks);
      int count = 0;
      double first;
      generate(e, 200, &first, &count, nullptr);
      total += count + (int)toks.size();
      printf("loop_elapsed_s %.0f tokens %d\n", now_s() - a, total);
      fflush(stdout);
    }
    printf("loop_tps %.2f\n", total / (now_s() - a));
  }

  if (tools_path && set_path) {
    std::string tools = read_file(tools_path), set = read_file(set_path);
    static char arena_mem[1 << 20];
    aij_arena_t ar = { arena_mem, sizeof arena_mem, 0 };
    aij_t *tl = aij_parse(&ar, tools.c_str(), tools.size(), nullptr);
    if (!tl || tl->type != AIJ_ARRAY) { fprintf(stderr, "aibench: bad tools\n"); return 1; }
    std::string sys =
      "You are Oak, the assistant built into RISC OS 8. Answer briefly, in British English. "
      "Use a tool when the person asks you to do something on this computer or asks about it.\n\n"
      "# Tools\n\nYou may call one or more functions to assist with the user query.\n\n"
      "You are provided with function signatures within <tools></tools> XML tags:\n<tools>";
    static char line[8192];
    for (const aij_t *x = tl->child; x; x = x->next) {
      aij_write(x, line, sizeof line);
      sys += "\n{\"type\": \"function\", \"function\": ";
      sys += line;
      sys += "}";
    }
    sys += "\n</tools>\n\nFor each function call, return a json object with function name and arguments within "
           "<tool_call></tool_call> XML tags:\n<tool_call>\n{\"name\": <function-name>, \"arguments\": "
           "<args-json-object>}\n</tool_call>";
    std::vector<llama_chat_message> m1 = { { "system", sys.c_str() } };
    std::string prefix = apply(e, m1, false);
    auto ptoks = tokenize(e, prefix, true);
    llama_memory_clear(llama_get_memory(e.ctx), true);
    double a = now_s();
    decode(e, ptoks);
    double tprefix = now_s() - a;
    printf("tool_prefix_tokens %zu\ntool_prefix_s %.2f\n", ptoks.size(), tprefix);
    fflush(stdout);

    int pass = 0, total = 0, strict = 0;
    double sum_first = 0, sum_answer = 0;
    size_t pos = 0;
    while (pos < set.size()) {
      size_t nl = set.find('\n', pos);
      if (nl == std::string::npos) nl = set.size();
      std::string l = set.substr(pos, nl - pos);
      pos = nl + 1;
      if (l.empty()) continue;
      ar.used = 0;
      tl = nullptr;
      aij_t *q = aij_parse(&ar, l.c_str(), l.size(), nullptr);
      if (!q) continue;
      const char *question = aij_str(q, "q", "");
      std::vector<llama_chat_message> m2 = { { "system", sys.c_str() }, { "user", question } };
      std::string full = apply(e, m2, true);
      if (e.qwen3) full += "<think>\n\n</think>\n\n";
      std::string suffix = full.substr(prefix.size());
      llama_memory_seq_rm(llama_get_memory(e.ctx), 0, (llama_pos)ptoks.size(), -1);
      auto stoks = tokenize(e, suffix, false);
      double b = now_s();
      decode(e, stoks);
      double decoded = now_s() - b;
      int count = 0;
      double first = 0;
      std::string out = generate(e, 96, &first, &count, "</tool_call>");
      double ans = now_s() - b;
      first += decoded;     /* to the first token from asking */
      sum_first += first;
      sum_answer += ans;

      const aij_t *want_tool = aij_get(q, "tool");
      const aij_t *want_args = aij_get(q, "args");
      aij_t *call = nullptr;
      if (out.find("<tool_call>") != std::string::npos) call = aij_find_object(&ar, out.c_str(), "<tool_call>");
      else call = aij_find_object(&ar, out.c_str(), "\"name\"") ? aij_find_object(&ar, out.c_str(), nullptr) : nullptr;
      const char *got = call ? aij_str(call, "name", nullptr) : nullptr;
      /* Lenient: a reply that is only a tool's name (some small models
       * answer "system_info" for a call with no arguments), as AI's loop
       * takes it (Doc.Plans.AI 4.4). */
      bool bare = false;
      static char bare_name[64];
      if (!got) {
        std::string w = out;
        while (!w.empty() && isspace((unsigned char)w.back())) w.pop_back();
        size_t a0 = w.find_first_not_of(" \n\t");
        w = a0 == std::string::npos ? "" : w.substr(a0);
        std::string nm = w.substr(0, w.find_first_of("#("));
        if (!nm.empty() && w.find_first_of(" \n\t") == std::string::npos &&
            tools.find("\"name\": \"" + nm + "\"") != std::string::npos) {
          snprintf(bare_name, sizeof bare_name, "%s", nm.c_str());
          got = bare_name;
          bare = true;
        }
      }
      const aij_t *gargs = call ? aij_get(call, "arguments") : nullptr;
      bool ok;
      if (want_tool == nullptr || want_tool->type == AIJ_NULL) {
        ok = (got == nullptr);
      } else {
        ok = false;
        if (got) {
          if (want_tool->type == AIJ_STRING) ok = strcmp(got, want_tool->str) == 0;
          else for (const aij_t *w = want_tool->child; w; w = w->next) if (strcmp(got, w->str) == 0) ok = true;
        }
        if (ok && want_args) {
          for (const aij_t *w = want_args->child; w; w = w->next) {
            if (strcmp(w->key, "*") == 0) {
              bool any = false;
              for (const aij_t *g = gargs ? gargs->child : nullptr; g; g = g->next) if (value_ok(g, w)) any = true;
              if (!any) ok = false;
            } else if (!value_ok(aij_get(gargs, w->key), w)) {
              ok = false;
            }
          }
        }
      }
      total++;
      if (ok) pass++;
      if (ok && !bare) strict++;
      std::string flat = out;
      for (auto &c : flat) if (c == '\n' || c == '\r') c = ' ';
      printf("q%02d %s %.2fs first %.2fs | %s | %s\n", total, ok ? "PASS" : "FAIL", ans, first, question,
             flat.c_str());
      fflush(stdout);
    }
    printf("tools_strict %d\ntools_pass %d\ntools_total %d\n", strict, pass, total); printf("tools_mean_answer_s %.2f\ntools_mean_first_token_s %.2f\n",
           sum_answer / total, sum_first / total);
  }
  printf("rss_end_mb %.1f\n", rss_mb());
  llama_sampler_free(e.smpl);
  llama_free(e.ctx);
  llama_model_free(e.model);
  return 0;
}
