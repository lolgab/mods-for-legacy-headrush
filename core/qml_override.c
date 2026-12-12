#include "qml_override.h"

#include "miniz.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_err(char* err, size_t err_size, const char* fmt, ...)
{
  if (!err || err_size == 0)
    return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, err_size, fmt, ap);
  va_end(ap);
}

/* the editor Loader's `source: blckEdt.visible ? curModuleUIFile... : ""` gets a nested ternary for the additive pedals */
static const char k_old[] = "visible ? curModuleUIFile";
static const char k_key[] = "/Pages/BlockDetails.qml";

static uint32_t rd_be32(const uint8_t* p)
{
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void wr_be32(uint8_t* p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v;
}

/* drops full-line // comments, trailing blanks and empty lines */
static size_t minify(const char* in, size_t n, char* out)
{
  size_t o = 0, i = 0;
  while (i < n)
  {
    size_t e = i;
    while (e < n && in[e] != '\n')
      ++e;
    size_t s = i, t = e;
    while (s < t && (in[s] == ' ' || in[s] == '\t'))
      ++s;
    while (t > s && (in[t - 1] == ' ' || in[t - 1] == '\t' || in[t - 1] == '\r'))
      --t;
    const bool comment = t - s >= 2 && in[s] == '/' && in[s + 1] == '/';
    if (t > s && !comment)
    {
      size_t keep = i; /* keep the leading indentation, drop only the trailing blanks */
      memcpy(out + o, in + keep, t - keep);
      o += t - keep;
      out[o++] = '\n';
    }
    i = e + 1;
  }
  return o;
}

static const uint8_t* find_mem(const uint8_t* h, size_t hl, const uint8_t* n, size_t nl, const uint8_t* from)
{
  if (nl == 0 || hl < nl)
    return NULL;
  const uint8_t* end = h + hl - nl;
  for (const uint8_t* p = from ? from : h; p <= end; ++p)
  {
    p = memchr(p, n[0], (size_t)(end - p) + 1);
    if (!p)
      return NULL;
    if (memcmp(p, n, nl) == 0)
      return p;
  }
  return NULL;
}

static bool break_key(uint8_t* data, size_t data_len, const char* key, char* err, size_t err_size)
{
  const size_t kl = strlen(key);
  uint8_t pat[16 + 2 * 96];
  if (kl > 95)
    return false;
  const uint8_t head[16] = {0xff, 0xff, 0xff, 0xff, (uint8_t)kl, 0, 0, 0, 0, 0, 0, 0, 0x10, 0, 0, 0};
  memcpy(pat, head, 16);
  for (size_t i = 0; i < kl; ++i)
    pat[16 + 2 * i] = (uint8_t)key[i], pat[17 + 2 * i] = 0;
  const uint8_t* k = find_mem(data, data_len, pat, 16 + 2 * kl, NULL);
  if (!k)
  {
    /* a file gets several edits in a row: the key may be broken already (by this very patcher) */
    pat[16 + 2 * (kl - 1)] = 'x';
    const uint8_t* b = find_mem(data, data_len, pat, 16 + 2 * kl, NULL);
    if (b && !find_mem(data, data_len, pat, 16 + 2 * kl, b + 1))
      return true;
  }
  if (!k || find_mem(data, data_len, pat, 16 + 2 * kl, k + 1))
  {
    set_err(err, err_size, "unit key \"%s\" not found exactly once", key);
    return false;
  }
  data[(size_t)(k - data) + 16 + 2 * (kl - 1)] = 'x';
  return true;
}

/* Replaces the one occurrence of `old` in the zlib-compressed (qCompress) source entry that contains it, recompresses into
 * the same slot and breaks the unit key `key`. */
static bool patch_zlib_entry(uint8_t* data, size_t data_len, const char* old, const char* repl, const char* key,
                             const char* what, char* err, size_t err_size)
{
  /* 1. the entry: [be32 L][be32 ulen][zlib stream ...] holding `old` exactly once */
  size_t entry = 0, hits = 0;
  uint8_t* text = NULL;
  size_t text_len = 0;
  const size_t ol = strlen(old);
  for (size_t i = 8; i + 16 < data_len; ++i)
  {
    if (data[i] != 0x78 || (data[i + 1] != 0x9c && data[i + 1] != 0xda && data[i + 1] != 0x01 && data[i + 1] != 0x5e))
      continue;
    const uint32_t L = rd_be32(data + i - 8), ulen = rd_be32(data + i - 4);
    if (!(ulen > 1000 && ulen < 400000 && L > 100 && L < 400000) || i - 4 + L > data_len)
      continue;
    uint8_t* buf = malloc(ulen + 1);
    if (!buf)
      continue;
    mz_ulong dl = ulen;
    if (mz_uncompress(buf, &dl, data + i, L - 4) == MZ_OK && dl == ulen)
    {
      buf[ulen] = 0;
      const uint8_t* a = find_mem(buf, ulen, (const uint8_t*)old, ol, NULL);
      if (a)
      {
        ++hits;
        entry = i - 8;
        free(text);
        text = buf;
        text_len = ulen;
        if (find_mem(buf, ulen, (const uint8_t*)old, ol, a + 1))
          hits = 99;
        continue;
      }
    }
    free(buf);
  }
  if (hits != 1)
  {
    free(text);
    set_err(err, err_size, "%s: edit point found %zu times (expected once); not a stock 2.7 Evil", what, hits);
    return false;
  }

  /* 2. new text */
  const size_t rl = strlen(repl);
  const uint8_t* at = find_mem(text, text_len, (const uint8_t*)old, ol, NULL);
  const size_t pre = (size_t)(at - text);
  char* nt = malloc(text_len + rl + 1);
  if (!nt)
  {
    free(text);
    set_err(err, err_size, "out of memory");
    return false;
  }
  memcpy(nt, text, pre);
  memcpy(nt + pre, repl, rl);
  memcpy(nt + pre + rl, text + pre + ol, text_len - pre - ol);
  size_t nlen = text_len - ol + rl;
  free(text);

  /* 3. compress into the old slot (comment and blank lines dropped if it does not fit) */
  const uint32_t L = rd_be32(data + entry);
  const size_t room = L - 4;
  mz_ulong zl = mz_compressBound((mz_ulong)nlen);
  uint8_t* z = malloc(zl);
  bool fits = false;
  if (z && mz_compress2(z, &zl, (const uint8_t*)nt, (mz_ulong)nlen, 9) == MZ_OK && zl <= room)
    fits = true;
  if (!fits && z)
  {
    char* mn = malloc(nlen + 1);
    if (mn)
    {
      const size_t mlen = minify(nt, nlen, mn);
      zl = mz_compressBound((mz_ulong)mlen);
      if (mz_compress2(z, &zl, (const uint8_t*)mn, (mz_ulong)mlen, 9) == MZ_OK && zl <= room)
      {
        fits = true;
        nlen = mlen;
      }
      free(mn);
    }
  }
  if (!fits)
  {
    set_err(err, err_size, "%s: edited source does not fit its slot (%lu > %zu bytes)", what, (unsigned long)zl, room);
    free(nt);
    free(z);
    return false;
  }
  uint8_t* body = data + entry + 4;
  memset(body, 0, L);
  wr_be32(body, (uint32_t)nlen);
  memcpy(body + 4, z, zl);
  free(nt);
  free(z);

  /* 4. break the unit key so the lookup misses and the (now edited) source is used */
  return break_key(data, data_len, key, err, err_size);
}

bool nam_qml_override_blockdetails(uint8_t* data, size_t data_len, const char* page_url, char* err, size_t err_size)
{
  if (strlen(page_url) > 120)
  {
    set_err(err, err_size, "QML page url too long");
    return false;
  }
  char repl[512];
  /* the additive pedals share Glorious Drive's editor slot (MorningGlory); on the MX5 and Gigboard that slot has a real
   * editor, Glorious Drive's own, so the pedal type decides too */
  snprintf(repl, sizeof(repl),
           "visible ? curModuleUIFile.translator.string.indexOf(\"MorningGlory\") >= 0 && moduleTypeProp && "
           "/^(NAM|Reverb)/.test(moduleTypeProp.translator.string) ? \"%s\" : curModuleUIFile",
           page_url);
  if (!patch_zlib_entry(data, data_len, k_old, repl, k_key, "BlockDetails.qml", err, err_size))
    return false;
  /* the picture on the left: for pedals without a picture of their own (the stock page falls back to Other.png and they
   * all end up here), a Loader of the drawn pedal; the art shows the stock fallback itself for everything else. The
   * fallback Image is written differently per model (Pedalboard, Gigboard, MX5): the first one present is edited. */
  static const struct
  {
    const char *img, *art;
  } k_pic[] = {
    {"Image {source: \"ModuleEditors/img/Other.png\"", "Loader {source: \"file:///usr/Evil/Resources/pedal_art.qml\""},
    {"Image { source: \"ModuleEditors/img/Other.png\"", "Loader { source: \"file:///usr/Evil/Resources/pedal_art.qml\""},
    {"Image { scale: 0.5; x: -50; y: -67; source: \"ModuleEditors/img/Other.png\"",
     "Loader { scale: 0.5; x: -50; y: -67; source: \"file:///usr/Evil/Resources/pedal_art.qml\""},
  };
  for (size_t i = 0; i < sizeof(k_pic) / sizeof(k_pic[0]); ++i)
  {
    char e2[256] = "";
    if (patch_zlib_entry(data, data_len, k_pic[i].img, k_pic[i].art, k_key, "BlockDetails.qml (picture)", e2, sizeof(e2)))
      return true;
    if (!strstr(e2, "found 0 times"))
    {
      set_err(err, err_size, "%s", e2);
      return false;
    }
  }
  set_err(err, err_size, "BlockDetails.qml (picture): no known fallback picture; not a stock 2.7 Evil");
  return false;
}

bool nam_qml_override_stomp(uint8_t* data, size_t data_len, char* err, size_t err_size)
{
  static const char key[] = "/Groups/SignalChainModuleStomps/ActiveStomp.qml";
  /* the overlay (knobs, model / algorithm caption) goes right after the stock LED picture, whose `source:` ends with
   * the bypassed LED's file name */
  static const char led_old[] = "Bypassed_3_StompSwitchLED.png\"";
  static const char led_new[] =
      "Bypassed_3_StompSwitchLED.png\"\n\t\t}\n\t\tLoader {\n\t\t\tanchors.fill: parent\n\t\t\tsource: "
      "signalChainModule.moduleName.indexOf(\"NAM\") == 0 || signalChainModule.moduleName.indexOf(\"Reverb\") == 0 ? "
      "\"file:///usr/Evil/Resources/rig_block.qml\" : \"\"\n\t\t\tonLoaded: item.m = signalChainModule";
  return patch_zlib_entry(data, data_len, led_old, led_new, key, "ActiveStomp.qml (overlay)", err, err_size);
}

bool nam_qml_override_encoder_field(uint8_t* data, size_t data_len, char* err, size_t err_size)
{
  /* numParams is the engine's NumEditParams; the tiles the pages replace are subtracted in front of it */
  static const char old[] = "int numParams: ";
  static const char repl[] =
      "int numParams: -(function(){var t=Evil.getProperty(\"/Engine/Patch/Chain/ModuleType\" + "
      "Evil.getProperty(\"/Engine/RedirCtrl/CurModule\").translator.index);var s=t && t.translator ? "
      "t.translator.string : \"\";return s.indexOf(\"NAM\") == 0 ? 1 : (s.indexOf(\"Reverb\") == 0 ? 2 : 0)})() + ";
  return patch_zlib_entry(data, data_len, old, repl, "/Pages/EncoderField.qml", "EncoderField.qml", err, err_size);
}

/* Replaces every occurrence of `old` in the NUL-terminated `*text` by `repl`; refuses unless there are exactly `want`. */
static bool replace_all(char** text, const char* old, const char* repl, size_t want, const char* what, char* err,
                        size_t err_size)
{
  const size_t ol = strlen(old), rl = strlen(repl), tl = strlen(*text);
  size_t hits = 0;
  for (const char* p = strstr(*text, old); p; p = strstr(p + ol, old))
    ++hits;
  if (hits != want)
  {
    set_err(err, err_size, "%s: \"%.40s\" found %zu times (expected %zu); not a stock 2.7 Evil", what, old, hits, want);
    return false;
  }
  char* out = malloc(tl + hits * rl + 1);
  if (!out)
  {
    set_err(err, err_size, "out of memory");
    return false;
  }
  size_t o = 0;
  const char* q = *text;
  for (const char* p = strstr(q, old); p; p = strstr(q, old))
  {
    memcpy(out + o, q, (size_t)(p - q));
    o += (size_t)(p - q);
    memcpy(out + o, repl, rl);
    o += rl;
    q = p + ol;
  }
  strcpy(out + o, q);
  free(*text);
  *text = out;
  return true;
}

/* Drops the blanks a QML/JS source does not need, in place: indentation, trailing blanks, blank lines, full-line //
 * comments, and blanks next to punctuation. String literals are kept as they are. */
static size_t squeeze(char* t)
{
  static const char punct[] = ";:{}(),?=<>&|![]\n";
  size_t o = 0;
  bool quoted = false;
  bool line_start = true;
  for (size_t i = 0; t[i];)
  {
    if (line_start)
    {
      while (t[i] == ' ' || t[i] == '\t' || t[i] == '\n')
        ++i;
      if (t[i] == '/' && t[i + 1] == '/')
      {
        while (t[i] && t[i] != '\n')
          ++i;
        continue;
      }
      line_start = false;
      continue;
    }
    const char c = t[i];
    if (!quoted && (c == ' ' || c == '\t'))
    {
      size_t j = i;
      while (t[j] == ' ' || t[j] == '\t')
        ++j;
      const char next = t[j] ? t[j] : '\n';
      if (!strchr(punct, t[o - 1]) && !strchr(punct, next))
        t[o++] = ' ';
      i = j;
      continue;
    }
    if (c == '"')
      quoted = !quoted;
    t[o++] = c;
    ++i;
    if (c == '\n')
      line_start = true;
  }
  t[o] = '\0';
  return o;
}

/* Counts the plain (uncompressed) qrc entries [be32 L][source, L bytes] that start with `head` and contain every one of
 * `marks`; the last one found is returned in *entry (offset of its length word) and *len. The source may start with a
 * few blanks before `head` (the Gigboard's Tuner.qml starts with a tab): the start is the one whose length word fits. */
static size_t find_plain_entry(const uint8_t* data, size_t data_len, const char* head, const char* const* marks,
                               size_t n_marks, size_t* entry, uint32_t* len)
{
  const size_t hl = strlen(head);
  size_t hits = 0;
  for (const uint8_t* p = find_mem(data, data_len, (const uint8_t*)head, hl, NULL); p;
       p = find_mem(data, data_len, (const uint8_t*)head, hl, p + 1))
  {
    const size_t at = (size_t)(p - data);
    for (size_t i = at; i + 4 > at; --i) /* i: candidate start of the source, `head` itself or up to 3 blanks before */
    {
      if (i < at && data[i] != ' ' && data[i] != '\t' && data[i] != '\r' && data[i] != '\n')
        break;
      if (i < 4)
        break;
      const uint32_t l = rd_be32(data + i - 4);
      if (l < 500 || l > 20000 || i + l > data_len || i + l < at + hl)
        continue;
      size_t m = 0;
      while (m < n_marks && find_mem(data + i, l, (const uint8_t*)marks[m], strlen(marks[m]), NULL))
        ++m;
      if (m == n_marks)
      {
        ++hits;
        *entry = i - 4;
        *len = l;
      }
      break;
    }
  }
  return hits;
}

/* Our own additions to the tiles: the pedal type of the current module, and the real parameter names of the additive
 * pedals in place of the Glorious Drive clone's DRIVE / LEVEL / TONE. Shorthands p() and o keep the result in the slot. */
static const char k_tile_helpers[] =
    "property bool fullColor: false\n"
    "function g(s){return Evil.getP(\"/Engine/\"+s)}\n"
    "function p(s){return g(\"RedirCtrl/\"+s+(index+1))}\n"
    "property real o: showPedalLock ? 0.5 : 1.0\n"
    "property var tp:g(\"Patch/Chain/ModuleType\"+g(\"RedirCtrl/CurModule\").translator.index)\n"
    "property string mt:tp&&tp.translator?tp.translator.string:\"\"\n"
    "function rn(n){var a=mt.indexOf(\"NAM\")==0,r=mt.indexOf(\"Reverb\")==0,"
    "i=[\"DRIVE\",\"LEVEL\",\"TONE\",\"GAIN\",\"LOW\",\"HIGH\"].indexOf(n.toUpperCase());"
    "return i<0||!(a||r)?n:(a?[\"MODEL\",\"INPUT\",\"OUTPUT\",\"CALIB\",\"OFF\",\"ON\"]:[\"DECAY\",\"MIX\",\"DAMPING\",n,n,n])[i]}\n"
    "function tx(q,k){return rn(q&&q.translator?q.translator[k]:\"\")}\n"
    "Loader{source:mt.indexOf(\"NAM\")==0?\"file:///usr/Evil/Resources/nam_fix.qml\":\"\";onLoaded:item.t=frame}";

bool nam_qml_override_encoder_tile(uint8_t* data, size_t data_len, char* err, size_t err_size)
{
  /* identified by its start and two lines only this file has */
  static const char* const k_marks[] = {"ParamNameHi%1", "frame.showPedalNoLock"};
  size_t entry = 0;
  uint32_t L = 0;
  const size_t hits = find_plain_entry(data, data_len, "import QtQuick 2.2\nimport QtQuick.Controls 1.2\nimport StateMap 1.0\n",
                                       k_marks, 2, &entry, &L);
  if (hits != 1)
  {
    set_err(err, err_size, "EncoderParamInfo.qml found %zu times (expected once); not the stock Pedalboard 2.7 Evil", hits);
    return false;
  }

  /* the stock source, edited: {old, new, expected count}, applied in order */
  static const struct
  {
    const char *old, *repl;
    size_t count;
  } k_edits[] = {
    /* imports the tiles do not use */
    {"import QtQuick.Controls 1.2\n", "", 1},
    {"import \"../Controls\"\n", "", 1},
    {"import \"../Controls/Knobs\"\n", "", 1},
    {"import \"../Controls/Menues\"\n", "", 1},
    {"import \"../Controls/Buttons\"\n", "", 1},
    {"import \"../GraphicFX\"\n", "", 1},
    /* shorthands, defined in k_tile_helpers */
    {"Evil.getProperty(\"/Engine/RedirCtrl/", "p(\"", 7},
    {"%1\".arg(frame.index+1))", "\")", 7},
    {"frame.showPedalLock ? 0.5 : 1.0", "o", 4},
    {"frame.", "", 11},
    /* the captions and the value go through rn() */
    {"prop: p(\"ParamNameHi\");", "prop: p(\"ParamNameHi\"); text: tx(prop,\"string\");", 1},
    {"prop: p(\"ParamNameLo\");", "prop: p(\"ParamNameLo\"); text: tx(prop,\"string\");", 1},
    {"textSize: 85; prop: p(\"ParamRedirected\");", "textSize: 85; prop: p(\"ParamRedirected\"); text: tx(prop,\"stringNoUnits\");", 1},
    {"allowLowercase: true }", "allowLowercase: true; text: tx(prop,\"stringUnits\") }", 1},
    {"property bool fullColor: false", k_tile_helpers, 1},
  };
  char* text = malloc((size_t)L + 1);
  if (!text)
  {
    set_err(err, err_size, "out of memory");
    return false;
  }
  memcpy(text, data + entry + 4, L);
  text[L] = '\0';
  for (size_t i = 0; i < sizeof(k_edits) / sizeof(k_edits[0]); ++i)
    if (!replace_all(&text, k_edits[i].old, k_edits[i].repl, k_edits[i].count, "EncoderParamInfo.qml", err, err_size))
    {
      free(text);
      return false;
    }
  const size_t qml_len = squeeze(text);
  if (qml_len > L)
  {
    set_err(err, err_size, "edited EncoderParamInfo.qml does not fit its slot (%zu > %u bytes)", qml_len, (unsigned)L);
    free(text);
    return false;
  }
  memset(data + entry + 4, ' ', L);
  memcpy(data + entry + 4, text, qml_len);
  free(text);
  return break_key(data, data_len, "/Groups/EncoderParamInfo.qml", err, err_size);
}

/* Drops the blanks at the start of every line, in place. QML gives them no meaning (no multi-line strings here). */
static size_t dedent(char* t)
{
  size_t o = 0;
  bool line_start = true;
  for (size_t i = 0; t[i]; ++i)
  {
    if (line_start && (t[i] == ' ' || t[i] == '\t'))
      continue;
    line_start = t[i] == '\n';
    t[o++] = t[i];
  }
  t[o] = '\0';
  return o;
}

bool nam_qml_override_tuner_tempo(uint8_t* data, size_t data_len, char* err, size_t err_size)
{
  static const char key[] = "/Pages/Tuner.qml";
  /* the read-only tempo box (TunerBPMInfo) gets a touch area of its own as its first child: tapping its left / right
   * half steps the tempo it already shows (its `prop`) down / up by 1 BPM. `.unnormalized +=`, not incValue(), whose
   * step is a normalized full-scale amount: incValue(1, ...) jumps straight to the end of the range. */
  static const char anchor[] = "headline: \"Tempo\"";
  static const char repl[] = "\nMouseArea { anchors.fill: parent; "
                             "onClicked: parent.prop.translator.unnormalized += mouseX < width / 2 ? -1 : 1 }\n"
                             "headline: \"Tempo\"";
  static const char* const marks[] = {anchor, "TunerBPMInfo", "/Engine/TempoCtrl/Tempo"};
  size_t entry = 0;
  uint32_t L = 0;
  const size_t hits = find_plain_entry(data, data_len, "import QtQuick 2.2", marks, 3, &entry, &L);
  if (hits == 0) /* not stored plain on this model: a compressed entry, same edit */
    return patch_zlib_entry(data, data_len, anchor, repl, key, "Tuner.qml", err, err_size);
  if (hits != 1)
  {
    set_err(err, err_size, "Tuner.qml found %zu times (expected once); not a stock 2.7 Evil", hits);
    return false;
  }
  char* text = malloc((size_t)L + 1);
  if (!text)
  {
    set_err(err, err_size, "out of memory");
    return false;
  }
  memcpy(text, data + entry + 4, L);
  text[L] = '\0';
  if (!replace_all(&text, anchor, repl, 1, "Tuner.qml", err, err_size))
  {
    free(text);
    return false;
  }
  size_t qml_len = strlen(text);
  if (qml_len > L) /* room for the touch area: drop the indentation, nothing else */
    qml_len = dedent(text);
  if (qml_len > L)
  {
    set_err(err, err_size, "edited Tuner.qml does not fit its slot (%zu > %u bytes)", qml_len, (unsigned)L);
    free(text);
    return false;
  }
  memset(data + entry + 4, ' ', L);
  memcpy(data + entry + 4, text, qml_len);
  free(text);
  return break_key(data, data_len, key, err, err_size);
}
