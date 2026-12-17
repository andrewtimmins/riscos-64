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
/* AIEngine: the model's task (Doc.Plans.AI 3).
 *
 * Started by the AI module when a request comes and none is running.  It
 * asks the module for its settings (AI_Engine 6), loads the model into
 * memory, says Hello, and then takes jobs (AI_Engine 1, Next): a list of
 * messages, which it puts through the model's chat template and answers,
 * a few tokens at a time (AI_Engine 2, Tokens), or a text to embed.  The
 * part of a prompt that is the same as the last one's is not computed
 * again (the KV cache is kept), and the system prompt's part, which
 * holds the tool list and is the same for every request, is saved to
 * disc the first time, so that a new start loads it rather than spends
 * seconds (on a Pi 3, a minute) computing it.  It ends when the module
 * says stop (idle, *AIStop, AI turned off) and says Goodbye.
 *
 * The task runs at time-shared priority 0, below the desktop; ggml's
 * worker threads are OS_Thread (Sources.Lib.llama riscos64.ggml-threads.h)
 * and inherit it.  Everything llama.cpp does that allocates is on this,
 * the task's own thread. */

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#include "llama.h"

extern "C" {
#include "kernel.h"
#include "swis.h"
#include "osthread.h"
#include "filenames.h"
#include "aijson.h"
#include "aiswi.h"
}

static double now_s()
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
  char b[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  /* the kernel's log (OS_ReadSysInfo 87), as modules' lines go */
  long to_screen = 1;
  if (_swix(OS_ReadSysInfo, _INR(0, 1) | _OUT(0), 87L, b, &to_screen) != NULL) fprintf(stderr, "%s\n", b);
}

static void fail(long job, const char *why)
{
  say("AIEngine: %s", why);
  (void)_swix(AI_Engine, _INR(0, 2), (long)AI_ENGINE_FAILED, job, why);
}

struct settings {
  std::string model;
  int threads = 0, context = 4096, quality = 1, priority = 0;
};

static settings read_settings()
{
  settings s;
  char buf[1024] = "";
  (void)_swix(AI_Engine, _INR(0, 2), (long)AI_ENGINE_CONFIG, buf, (long)sizeof buf);
  for (char *p = buf; *p;) {
    char *e = strchr(p, '\n');
    if (e) *e = 0;
    char *v = strchr(p, ' ');
    if (v) {
      *v++ = 0;
      if (!strcmp(p, "model")) s.model = v;
      else if (!strcmp(p, "threads")) s.threads = atoi(v);
      else if (!strcmp(p, "context")) s.context = atoi(v);
      else if (!strcmp(p, "quality")) s.quality = atoi(v);
      else if (!strcmp(p, "priority")) s.priority = atoi(v);
    }
    if (!e) break;
    p = e + 1;
  }
  return s;
}

struct engine {
  llama_model *model = nullptr;
  llama_context *ctx = nullptr, *ectx = nullptr;
  const llama_vocab *vocab = nullptr;
  std::string tmpl;
  bool qwen3 = false;
  std::vector<llama_token> have;        /* what sequence 0 of the KV cache holds, in order */
  /* the system prompts kept whole, each in a sequence of its own (1 and
   * 2): the routing step's and the answer's, so that neither costs the
   * other's place (17/12/2026: with one, each question computed both) */
  struct { std::vector<llama_token> pre; unsigned long used; } slot[2];
  unsigned long uses = 0;
  std::string cache_dir;                /* POSIX name of the directory for prefix caches */
  int n_ctx = 4096;
};

static std::vector<llama_token> tokenize(engine &e, const std::string &s, bool first)
{
  std::vector<llama_token> t(s.size() + 16);
  int n = llama_tokenize(e.vocab, s.c_str(), (int)s.size(), t.data(), (int)t.size(), first, true);
  if (n < 0) {
    t.resize(-n);
    n = llama_tokenize(e.vocab, s.c_str(), (int)s.size(), t.data(), (int)t.size(), first, true);
  }
  t.resize(n > 0 ? n : 0);
  return t;
}

static std::string apply(engine &e, std::vector<llama_chat_message> &m, bool add_ass)
{
  std::vector<char> b(16384);
  const char *t = e.tmpl.empty() ? nullptr : e.tmpl.c_str();
  int n = llama_chat_apply_template(t, m.data(), m.size(), add_ass, b.data(), (int)b.size());
  if (n > (int)b.size()) {
    b.resize(n + 1);
    n = llama_chat_apply_template(t, m.data(), m.size(), add_ass, b.data(), (int)b.size());
  }
  return n > 0 ? std::string(b.data(), n) : std::string();
}

static bool decode(engine &e, const llama_token *toks, size_t n)
{
  int nb = (int)llama_n_batch(e.ctx);
  for (size_t i = 0; i < n; i += nb) {
    int k = (int)std::min<size_t>(nb, n - i);
    if (llama_decode(e.ctx, llama_batch_get_one(const_cast<llama_token *>(toks) + i, k)) != 0) return false;
  }
  return true;
}

static unsigned long hash_tokens(const std::vector<llama_token> &t, size_t n)
{
  unsigned long h = 1469598103934665603ul;
  for (size_t i = 0; i < n; i++) h = (h ^ (unsigned long)t[i]) * 1099511628211ul;
  return h;
}

/* Puts the prompt in the KV cache.  What is the same as the last prompt
 * stays.  The long system prompt (the routing step's, with its examples
 * and the tools) is kept whole in sequence 1 and copied to sequence 0
 * whenever a prompt starts with it, so that the answers in between do
 * not cost it again; on a new start it is loaded from the state saved on
 * disc the first time, rather than computed (Doc.Plans.AI 3.1). */
/* The saved prompt states beside the model: at most four, the oldest
 * removed (each is tens of MB: on 17/12/2026 a new one a minute filled the
 * Pinebook's disc). */
static void prune_states(const std::string &dir)
{
  DIR *d = opendir(dir.c_str());
  std::vector<std::pair<time_t, std::string>> f;
  if (d == nullptr) return;
  for (struct dirent *x; (x = readdir(d)) != nullptr;) {
    struct stat st;
    std::string n = dir + "/" + x->d_name;
    if (strncmp(x->d_name, "prefix-", 7) == 0 && stat(n.c_str(), &st) == 0) f.push_back({ st.st_mtime, n });
  }
  closedir(d);
  std::sort(f.begin(), f.end());
  for (size_t i = 0; i + 4 < f.size(); i++) {
    unlink(f[i].second.c_str());
    say("AIEngine: removed an old saved prompt state, %s", f[i].second.c_str());
  }
}

static bool prepare(engine &e, const std::vector<llama_token> &toks, size_t sys_len, bool save, size_t *fresh)
{
  size_t same = 0;
  llama_memory_t mem = llama_get_memory(e.ctx);
  while (same < e.have.size() && same < toks.size() && e.have[same] == toks[same]) same++;
  if (sys_len > 120 && sys_len < toks.size() && same < sys_len) {
    int k = -1;
    for (int i = 0; i < 2; i++)
      if (e.slot[i].pre.size() == sys_len && std::equal(e.slot[i].pre.begin(), e.slot[i].pre.end(), toks.begin())) k = i;
    llama_memory_seq_rm(mem, 0, -1, -1);
    e.have.clear();
    if (k < 0) {
      char name[600];
      std::vector<llama_token> got(sys_len);
      size_t n = 0;
      k = e.slot[0].used <= e.slot[1].used ? 0 : 1;        /* the one used longest ago */
      snprintf(name, sizeof name, "%s/prefix-%016lx-%zu", e.cache_dir.c_str(), hash_tokens(toks, sys_len), sys_len);
      if (save && !e.cache_dir.empty() && access(name, R_OK) == 0 &&
          llama_state_seq_load_file(e.ctx, name, 0, got.data(), got.size(), &n) > 0 && n == sys_len &&
          memcmp(got.data(), toks.data(), n * sizeof(llama_token)) == 0) {
        say("AIEngine: a system prompt's %zu tokens loaded from its saved state", sys_len);
      } else {
        llama_memory_seq_rm(mem, 0, -1, -1);
        double a = now_s();
        if (!decode(e, toks.data(), sys_len)) return false;
        size_t saved = !save || e.cache_dir.empty() ? 0 : llama_state_seq_save_file(e.ctx, name, 0, toks.data(), sys_len);
        if (saved) prune_states(e.cache_dir);
        say("AIEngine: a system prompt's %zu tokens took %.1f s; %s", sys_len, now_s() - a,
            saved ? "saved for the next start" : "not saved");
      }
      llama_memory_seq_rm(mem, k + 1, -1, -1);
      llama_memory_seq_cp(mem, 0, k + 1, 0, (llama_pos)sys_len);
      e.slot[k].pre.assign(toks.begin(), toks.begin() + sys_len);
    } else {
      llama_memory_seq_cp(mem, k + 1, 0, 0, (llama_pos)sys_len);
    }
    e.slot[k].used = ++e.uses;
    e.have.assign(toks.begin(), toks.begin() + sys_len);
    same = sys_len;
  } else {
    if (same == toks.size() && same > 0) same--;          /* at least one to decode, for the logits */
    llama_memory_seq_rm(mem, 0, (llama_pos)same, -1);
    e.have.resize(same);
  }
  *fresh = toks.size() - same;
  if (!decode(e, toks.data() + same, toks.size() - same)) return false;
  e.have.insert(e.have.end(), toks.begin() + same, toks.end());
  return true;
}

static void run_job(engine &e, long id, aij_t *job)
{
  const aij_t *msgs = aij_get(job, "messages");
  int max_tokens = (int)aij_num(job, "max_tokens", 512);
  double temp = aij_num(job, "temperature", 0.4);
  if (msgs == nullptr || msgs->type != AIJ_ARRAY || msgs->count == 0) { fail(id, "a job with no messages"); return; }

  std::vector<llama_chat_message> m;
  for (const aij_t *x = msgs->child; x; x = x->next)
    m.push_back({ aij_str(x, "role", "user"), aij_str(x, "content", "") });
  std::string prompt = apply(e, m, true);
  if (prompt.empty()) { fail(id, "the model's chat template could not be applied"); return; }
  if (e.qwen3) prompt += "<think>\n\n</think>\n\n";
  if (getenv("AIEngine$Debug") && !e.cache_dir.empty()) {
    FILE *f = fopen((e.cache_dir + "/lastprompt").c_str(), "w");
    if (f) { fwrite(prompt.data(), 1, prompt.size(), f); fclose(f); }
  }
  std::vector<llama_chat_message> m1 = { m[0] };
  std::string sys = !strcmp(m[0].role, "system") ? apply(e, m1, false) : std::string();
  auto toks = tokenize(e, prompt, true);
  size_t sys_len = 0;
  /* only the prompts the module marks as worth keeping (the routing
   * step's and the answer's): a tool's arguments prompt is not */
  if (!sys.empty() && aij_num(job, "cache", 0) != 0 && prompt.compare(0, sys.size(), sys) == 0)
    sys_len = tokenize(e, sys, true).size();
  if ((int)toks.size() + max_tokens > e.n_ctx) {
    if ((int)toks.size() + 64 > e.n_ctx) { fail(id, "The question is too long for the model"); return; }
    max_tokens = e.n_ctx - (int)toks.size();
  }

  double t0 = now_s();
  size_t fresh = 0;
  /* Saving the routing prompt's state to disc is off unless AIEngine$SaveState
   * is set: on 17/12/2026 both boards hung about 20 s after the engine
   * wrote one (69 and 66 MB), and a plain write of the same size and pattern
   * did not (Tools: aiwrite), so it waits until that is understood. */
  static const bool save_state = getenv("AIEngine$SaveState") != nullptr;
  if (!prepare(e, toks, sys_len, save_state && aij_num(job, "cache", 0) >= 2, &fresh)) { e.have.clear(); fail(id, "the model could not take the prompt"); return; }

  llama_sampler *smpl = llama_sampler_chain_init(llama_sampler_chain_default_params());
  /* A grammar (the routing step's names, a tool's arguments): the reply
   * can only be one of its sentences (Doc.Plans.AI 4.4). */
  const char *gram = aij_str(job, "grammar", nullptr);
  if (gram && *gram) {
    llama_sampler *g = llama_sampler_init_grammar(e.vocab, gram, "root");
    if (g == nullptr) { llama_sampler_free(smpl); fail(id, "the job's grammar could not be read"); return; }
    llama_sampler_chain_add(smpl, g);
  }
  if (temp <= 0.05) {
    llama_sampler_chain_add(smpl, llama_sampler_init_greedy());
  } else {
    llama_sampler_chain_add(smpl, llama_sampler_init_top_k(40));
    llama_sampler_chain_add(smpl, llama_sampler_init_top_p(0.9f, 1));
    llama_sampler_chain_add(smpl, llama_sampler_init_temp((float)temp));
    llama_sampler_chain_add(smpl, llama_sampler_init_dist((uint32_t)time(nullptr)));
  }
  std::string pending, all;
  double first = 0, t_gen = now_s(), last_send = now_s();
  int count = 0;
  bool cancelled = false;
  for (int i = 0; i < max_tokens; i++) {
    llama_token t = llama_sampler_sample(smpl, e.ctx, -1);
    if (i == 0) first = now_s() - t0;
    if (llama_vocab_is_eog(e.vocab, t)) break;
    char b[256];
    int n = llama_token_to_piece(e.vocab, t, b, sizeof b, 0, false);
    if (n > 0) { pending.append(b, n); all.append(b, n); }
    count++;
    if (pending.size() > 24 || now_s() - last_send > 0.08) {
      if (_swix(AI_Engine, _INR(0, 3), (long)AI_ENGINE_TOKENS, id, pending.data(), (long)pending.size()) != NULL) {
        cancelled = true;
        break;
      }
      pending.clear();
      last_send = now_s();
    }
    if (all.find("</tool_call>") != std::string::npos) break;
    if (llama_decode(e.ctx, llama_batch_get_one(&t, 1)) != 0) break;
    e.have.push_back(t);
  }
  llama_sampler_free(smpl);
  if (!cancelled && !pending.empty() &&
      _swix(AI_Engine, _INR(0, 3), (long)AI_ENGINE_TOKENS, id, pending.data(), (long)pending.size()) != NULL)
    cancelled = true;
  double gen = now_s() - t_gen;
  uint32_t st[8] = { (uint32_t)count, (uint32_t)(gen > 0 ? count * 100.0 / gen : 0), (uint32_t)(first * 1000),
                     (uint32_t)toks.size(), (uint32_t)fresh, 0, 0, 0 };
  (void)_swix(AI_Engine, _INR(0, 2), (long)AI_ENGINE_DONE, id, st);
  if (cancelled) say("AIEngine: job %ld cancelled after %d tokens", id, count);
}

static void run_embed(engine &e, long id, const char *text)
{
  if (e.ectx == nullptr) {
    llama_context_params cp = llama_context_default_params();
    cp.n_ctx = 512;
    cp.n_batch = 512;
    cp.n_ubatch = 512;
    cp.embeddings = true;
    cp.pooling_type = LLAMA_POOLING_TYPE_MEAN;
    cp.n_threads = cp.n_threads_batch = llama_n_threads(e.ctx);
    e.ectx = llama_init_from_model(e.model, cp);
    if (!e.ectx) { fail(id, "no context for embeddings"); return; }
  }
  auto toks = tokenize(e, text, true);
  if (toks.size() > 512) toks.resize(512);
  llama_memory_clear(llama_get_memory(e.ectx), true);
  if (llama_decode(e.ectx, llama_batch_get_one(toks.data(), (int)toks.size())) != 0) { fail(id, "the embedding failed"); return; }
  const float *v = llama_get_embeddings_seq(e.ectx, 0);
  int n = llama_model_n_embd(e.model);
  if (!v) { fail(id, "the model gave no embedding"); return; }
  (void)_swix(AI_Engine, _INR(0, 3), (long)AI_ENGINE_TOKENS, id, v, (long)(n * sizeof(float)));
  uint32_t st[8] = { (uint32_t)toks.size(), 0, 0, (uint32_t)toks.size(), (uint32_t)toks.size(), 0, 0, 0 };
  (void)_swix(AI_Engine, _INR(0, 2), (long)AI_ENGINE_DONE, id, st);
}

int main(int argc, char **argv)
{
  (void)argc;
  (void)argv;
  llama_log_set([](ggml_log_level lvl, const char *text, void *) {
    if (lvl == GGML_LOG_LEVEL_ERROR) {           /* not the loader's progress dots (CONT) */
      char b[300];
      snprintf(b, sizeof b, "AIEngine: llama: %s", text);
      size_t n = strlen(b);
      while (n && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0;
      long s = 1;
      (void)_swix(OS_ReadSysInfo, _INR(0, 1) | _OUT(0), 87L, b, &s);
    }
  }, nullptr);

  settings s = read_settings();
  osthread_set_scheduling(0, OSTHREAD_TIMESHARED, s.priority > 0 ? 1 : 0, -2);
  if (s.model.empty()) { fail(0, "no model setting (is the AI module running?)"); return 1; }
  char posix[600];
  if (filename_to_posix(s.model.c_str(), posix, sizeof posix) < 0) snprintf(posix, sizeof posix, "%s", s.model.c_str());
  int cpus = (int)sysconf(_SC_NPROCESSORS_ONLN);
  int threads = s.threads > 0 ? s.threads : (cpus > 4 ? 4 : cpus > 1 ? cpus - 1 : 1);

  llama_backend_init();
  engine e;
  double t0 = now_s();
  llama_model_params mp = llama_model_default_params();
  mp.load_mode = LLAMA_LOAD_MODE_NONE;
  e.model = llama_model_load_from_file(posix, mp);
  if (!e.model) {
    std::string w = "the model " + s.model + " could not be loaded";
    fail(0, w.c_str());
    return 1;
  }
  llama_context_params cp = llama_context_default_params();
  e.n_ctx = s.context;
  cp.n_ctx = s.context;
  cp.n_batch = 256;
  cp.n_ubatch = 256;
  cp.n_threads = threads;
  cp.n_threads_batch = threads;
  cp.n_seq_max = 3;
  cp.kv_unified = true;
  cp.flash_attn_type = LLAMA_FLASH_ATTN_TYPE_ENABLED;
  cp.type_k = GGML_TYPE_Q8_0;
  cp.type_v = GGML_TYPE_Q8_0;
  e.ctx = llama_init_from_model(e.model, cp);
  if (!e.ctx) { fail(0, "Not enough memory for the AI model's context"); return 1; }
  e.vocab = llama_model_get_vocab(e.model);
  const char *t = llama_model_chat_template(e.model, nullptr);
  if (t) e.tmpl = t;
  char arch[64] = "", desc[128] = "";
  llama_model_meta_val_str(e.model, "general.architecture", arch, sizeof arch);
  llama_model_desc(e.model, desc, sizeof desc);
  e.qwen3 = strncmp(arch, "qwen3", 5) == 0;
  /* the prefix caches beside the model: <model>-cache */
  e.cache_dir = std::string(posix) + "-cache";
  if (access(e.cache_dir.c_str(), W_OK) != 0 && mkdir(e.cache_dir.c_str(), 0755) != 0) e.cache_dir.clear();

  long mem_kb = (long)((llama_model_size(e.model) + llama_state_get_size(e.ctx)) / 1024);
  say("AIEngine: %s loaded in %.1f s: %s, %d threads of %d CPUs, context %d", s.model.c_str(), now_s() - t0, desc,
      threads, cpus, s.context);
  (void)_swix(AI_Engine, _INR(0, 2), (long)AI_ENGINE_HELLO, desc, mem_kb);

  std::vector<char> buf(256 * 1024);
  std::vector<char> arena(2 * 1024 * 1024);
  for (;;) {
    long r0 = 0, r1 = 0;
    if (_swix(AI_Engine, _INR(0, 3) | _OUTR(0, 1), (long)AI_ENGINE_NEXT, buf.data(), (long)buf.size(), 100L, &r0, &r1) != NULL)
      break;
    if (r0 == AI_NEXT_STOP) break;
    if (r0 == AI_NEXT_SMALL) { buf.resize((size_t)r1 + 1024); continue; }
    if (r0 <= 0) continue;
    aij_arena_t a = { arena.data(), arena.size(), 0 };
    aij_t *job = aij_parse(&a, buf.data(), (size_t)r1, nullptr);
    if (job == nullptr) {
      arena.resize(arena.size() * 2);
      a = { arena.data(), arena.size(), 0 };
      job = aij_parse(&a, buf.data(), (size_t)r1, nullptr);
    }
    if (job == nullptr) {
      char why[200];
      snprintf(why, sizeof why, "the job could not be read (%ld bytes: %.80s ... %.40s)", r1, buf.data(),
               r1 > 40 ? buf.data() + r1 - 40 : buf.data());
      fail(r0, why);
      continue;
    }
    const char *em = aij_str(job, "embed", nullptr);
    if (em) run_embed(e, r0, em);
    else run_job(e, r0, job);
  }
  (void)_swix(AI_Engine, _IN(0), (long)AI_ENGINE_GOODBYE);
  say("AIEngine: stopping");
  if (e.ectx) llama_free(e.ectx);
  llama_free(e.ctx);
  llama_model_free(e.model);
  return 0;
}
