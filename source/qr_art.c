/* qr_art.c -- a picture in the black bars around the game.
 *
 * The runner keeps the game's aspect ratio: RenderSurface_AspectAdjusted draws
 * the application surface as large as it fits in the window, centred, and what
 * is left stays black. Here, right before the frame is presented, the bars at
 * the sides get the edges of a picture the size of the window. Only those edges
 * are kept (art/sides.rgb: a quarter of a 1920x1080 picture from each side, next
 * to each other). The rectangle is the runner's own arithmetic on its own
 * variables, worked out every frame: the game can resize its surface.
 *
 * Drawn from the frame's present hook, as dantheman_nx's mark is: OpenGL ES 2,
 * a small program of its own, and everything the draw changes is read from the
 * GL first and put back, because the engine keeps its own account of the GL's
 * state. MIT.
 */
#include <GLES2/gl2.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "gl_layer.h"
#include "qr.h"
#include "util.h"

#define ART_W 960
#define ART_H 1080
extern const uint8_t qr_art[ART_W * ART_H * 3];

/* the runner's variables */
static const int *g_app_w, *g_app_h;
static const uint8_t *g_keep_aspect;

static int g_state; /* 0 not tried, 1 ready, -1 off */
static GLuint g_tex, g_prog;
static GLint g_u_rect, g_u_part;
static int g_w, g_h;

/* ------------------------------------------------------------------ the GL */
#define F(ret, name, args) ret(*name) args
static struct {
  F(void, GetIntegerv, (GLenum, GLint *));
  F(void, GetBooleanv, (GLenum, GLboolean *));
  F(GLboolean, IsEnabled, (GLenum));
  F(void, Enable, (GLenum));
  F(void, Disable, (GLenum));
  F(void, Viewport, (GLint, GLint, GLsizei, GLsizei));
  F(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean));
  F(void, ActiveTexture, (GLenum));
  F(void, GenTextures, (GLsizei, GLuint *));
  F(void, BindTexture, (GLenum, GLuint));
  F(void, TexParameteri, (GLenum, GLenum, GLint));
  F(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *));
  F(void, BindBuffer, (GLenum, GLuint));
  F(void, BindFramebuffer, (GLenum, GLuint));
  F(GLuint, CreateShader, (GLenum));
  F(void, ShaderSource, (GLuint, GLsizei, const GLchar **, const GLint *));
  F(void, CompileShader, (GLuint));
  F(void, GetShaderiv, (GLuint, GLenum, GLint *));
  F(void, DeleteShader, (GLuint));
  F(GLuint, CreateProgram, (void));
  F(void, AttachShader, (GLuint, GLuint));
  F(void, BindAttribLocation, (GLuint, GLuint, const GLchar *));
  F(void, LinkProgram, (GLuint));
  F(void, GetProgramiv, (GLuint, GLenum, GLint *));
  F(void, DeleteProgram, (GLuint));
  F(void, UseProgram, (GLuint));
  F(GLint, GetUniformLocation, (GLuint, const GLchar *));
  F(void, Uniform1i, (GLint, GLint));
  F(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat));
  F(void, GetVertexAttribiv, (GLuint, GLenum, GLint *));
  F(void, GetVertexAttribPointerv, (GLuint, GLenum, void **));
  F(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *));
  F(void, EnableVertexAttribArray, (GLuint));
  F(void, DisableVertexAttribArray, (GLuint));
  F(void, DrawArrays, (GLenum, GLint, GLsizei));
  F(GLenum, GetError, (void));
} G;

#define L(name) (G.name = (void *)dcr_gl_lookup("gl" #name))
static int gl_ready(void) {
  L(GetIntegerv), L(GetBooleanv), L(IsEnabled), L(Enable), L(Disable), L(Viewport), L(ColorMask);
  L(ActiveTexture), L(GenTextures), L(BindTexture), L(TexParameteri), L(TexImage2D), L(BindBuffer);
  L(BindFramebuffer), L(CreateShader), L(ShaderSource), L(CompileShader), L(GetShaderiv), L(DeleteShader);
  L(CreateProgram), L(AttachShader), L(BindAttribLocation), L(LinkProgram), L(GetProgramiv);
  L(DeleteProgram), L(UseProgram), L(GetUniformLocation), L(Uniform1i), L(Uniform4f);
  L(GetVertexAttribiv), L(GetVertexAttribPointerv), L(VertexAttribPointer), L(EnableVertexAttribArray);
  L(DisableVertexAttribArray), L(DrawArrays), L(GetError);
  void *const *slot = (void *const *)&G; /* every member is one function pointer */
  for (unsigned i = 0; i < sizeof G / sizeof *slot; i++)
    if (!slot[i])
      return 0;
  return 1;
}

/* The quad's program: where it goes in clip space, and which part of the
 * picture it shows. */
static const char k_vertex[] = "attribute vec2 a;\n"
                               "uniform vec4 rect;\n"
                               "uniform vec4 part;\n"
                               "varying vec2 uv;\n"
                               "void main() {\n"
                               "  uv = part.xy + a * part.zw;\n"
                               "  gl_Position = vec4(rect.xy + a * rect.zw, 0.0, 1.0);\n"
                               "}\n";
static const char k_fragment[] = "precision mediump float;\n"
                                 "uniform sampler2D picture;\n"
                                 "varying vec2 uv;\n"
                                 "void main() { gl_FragColor = vec4(texture2D(picture, uv).rgb, 1.0); }\n";

static GLuint shader(GLenum type, const char *source) {
  GLint ok = 0;
  const GLuint s = G.CreateShader(type);
  G.ShaderSource(s, 1, &source, NULL);
  G.CompileShader(s);
  G.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (ok)
    return s;
  G.DeleteShader(s);
  return 0;
}

/* The engine's program stays the current one. */
static GLuint make_program(void) {
  GLint ok = 0, current = 0;
  const GLuint v = shader(GL_VERTEX_SHADER, k_vertex), f = shader(GL_FRAGMENT_SHADER, k_fragment);
  GLuint p = v && f ? G.CreateProgram() : 0;
  if (p) {
    G.AttachShader(p, v);
    G.AttachShader(p, f);
    G.BindAttribLocation(p, 0, "a");
    G.LinkProgram(p);
    G.GetProgramiv(p, GL_LINK_STATUS, &ok);
  }
  if (v)
    G.DeleteShader(v);
  if (f)
    G.DeleteShader(f);
  if (!ok) {
    if (p)
      G.DeleteProgram(p);
    return 0;
  }
  g_u_rect = G.GetUniformLocation(p, "rect");
  g_u_part = G.GetUniformLocation(p, "part");
  G.GetIntegerv(GL_CURRENT_PROGRAM, &current);
  G.UseProgram(p);
  G.Uniform1i(G.GetUniformLocation(p, "picture"), 0);
  G.UseProgram((GLuint)current);
  return p;
}

/* The engine's own texture binding is put back. */
static GLuint upload(void) {
  GLint active = GL_TEXTURE0, bound = 0;
  GLuint tex = 0;
  G.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
  G.ActiveTexture(GL_TEXTURE0);
  G.GetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
  G.GenTextures(1, &tex);
  G.BindTexture(GL_TEXTURE_2D, tex);
  G.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  G.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  G.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); /* not a power of two */
  G.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  /* a row is 2880 bytes: right under any GL_UNPACK_ALIGNMENT the engine has set */
  G.TexImage2D(GL_TEXTURE_2D, 0, GL_RGB, ART_W, ART_H, 0, GL_RGB, GL_UNSIGNED_BYTE, qr_art);
  G.BindTexture(GL_TEXTURE_2D, (GLuint)bound);
  G.ActiveTexture((GLenum)active);
  return tex;
}

/* ---------------------------------------------------------------- the bars */
typedef struct {
  int x, y, w, h; /* window pixels, from the top left */
} Bar;

/* RenderSurface_AspectAdjusted's arithmetic: as wide as the window if that
 * leaves room above and below (no picture for those: they stay black), else as
 * high as the window. A bar takes the pixel the game's edge only partly covers.
 * The number of bars: 0 or 2, left then right. */
static int find_bars(Bar bar[2]) {
  const int sw = *g_app_w, sh = *g_app_h;
  if (!*g_keep_aspect || sw <= 0 || sh <= 0)
    return 0;
  if ((float)g_w * (float)sh / (float)sw < (float)g_h)
    return 0;
  const float fit_w = (float)g_h * (float)sw / (float)sh;
  const int side = (int)ceilf(((float)g_w - fit_w) * 0.5f);
  if (side <= 0)
    return 0;
  bar[0] = (Bar){0, 0, side, g_h};
  bar[1] = (Bar){g_w - side, 0, side, g_h};
  return 2;
}

/* the capabilities turned off for the draw */
static const GLenum k_off[] = {GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_STENCIL_TEST,
                               GL_SAMPLE_ALPHA_TO_COVERAGE, GL_SAMPLE_COVERAGE};
#define NOFF (sizeof k_off / sizeof k_off[0])
#define MAX_ATTRIBS 16

static GLenum draw_bars(const Bar *bar, int n) {
  static const GLfloat k_quad[8] = {0, 0, 1, 0, 0, 1, 1, 1};

  /* ---- save ---- */
  GLint program = 0, active = GL_TEXTURE0, bound = 0, abuf = 0, fbo = 0, vp[4] = {0};
  GLint attribs = 0, a_on[MAX_ATTRIBS] = {0}, a_size = 4, a_type = GL_FLOAT, a_norm = 0, a_stride = 0, a_buf = 0;
  void *a_ptr = NULL;
  GLboolean mask[4] = {1, 1, 1, 1}, off_was[NOFF];
  G.GetIntegerv(GL_CURRENT_PROGRAM, &program);
  G.GetIntegerv(GL_ACTIVE_TEXTURE, &active);
  G.ActiveTexture(GL_TEXTURE0);
  G.GetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
  G.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &abuf);
  G.GetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
  G.GetIntegerv(GL_VIEWPORT, vp);
  G.GetBooleanv(GL_COLOR_WRITEMASK, mask);
  for (unsigned i = 0; i < NOFF; i++)
    off_was[i] = G.IsEnabled(k_off[i]);
  G.GetIntegerv(GL_MAX_VERTEX_ATTRIBS, &attribs);
  if (attribs > MAX_ATTRIBS)
    attribs = MAX_ATTRIBS;
  for (int i = 0; i < attribs; i++)
    G.GetVertexAttribiv((GLuint)i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &a_on[i]);
  G.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_SIZE, &a_size);
  G.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_TYPE, &a_type);
  G.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &a_norm);
  G.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &a_stride);
  G.GetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &a_buf);
  G.GetVertexAttribPointerv(0, GL_VERTEX_ATTRIB_ARRAY_POINTER, &a_ptr);

  /* ---- draw ---- */
  G.BindFramebuffer(GL_FRAMEBUFFER, 0);
  G.Viewport(0, 0, g_w, g_h);
  for (unsigned i = 0; i < NOFF; i++)
    if (off_was[i])
      G.Disable(k_off[i]);
  G.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  G.UseProgram(g_prog);
  G.BindTexture(GL_TEXTURE_2D, g_tex);
  for (int i = 1; i < attribs; i++) /* only attribute 0 is the draw's */
    if (a_on[i])
      G.DisableVertexAttribArray((GLuint)i);
  G.BindBuffer(GL_ARRAY_BUFFER, 0);
  G.EnableVertexAttribArray(0);
  G.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, k_quad);
  const float w = (float)g_w, h = (float)g_h;
  for (int i = 0; i < n; i++) {
    const Bar *b = &bar[i];
    G.Uniform4f(g_u_rect, 2.0f * (float)b->x / w - 1.0f, 1.0f - 2.0f * (float)b->y / h, 2.0f * (float)b->w / w,
                -2.0f * (float)b->h / h);
    /* A quarter of the window's width is half of the picture kept: left, from
     * its left edge; right, up to its right edge. A wider bar stretches it. */
    float part = 2.0f * (float)b->w / w;
    if (part > 0.5f)
      part = 0.5f;
    G.Uniform4f(g_u_part, i ? 1.0f - part : 0.0f, 0.0f, part, 1.0f);
    G.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }
  const GLenum err = G.GetError();

  /* ---- restore ---- */
  G.BindBuffer(GL_ARRAY_BUFFER, (GLuint)a_buf);
  G.VertexAttribPointer(0, a_size, (GLenum)a_type, (GLboolean)a_norm, a_stride, a_ptr);
  G.BindBuffer(GL_ARRAY_BUFFER, (GLuint)abuf);
  if (!a_on[0])
    G.DisableVertexAttribArray(0);
  for (int i = 1; i < attribs; i++)
    if (a_on[i])
      G.EnableVertexAttribArray((GLuint)i);
  G.BindTexture(GL_TEXTURE_2D, (GLuint)bound);
  G.ActiveTexture((GLenum)active);
  G.UseProgram((GLuint)program);
  G.ColorMask(mask[0], mask[1], mask[2], mask[3]);
  for (unsigned i = 0; i < NOFF; i++)
    if (off_was[i])
      G.Enable(k_off[i]);
  G.Viewport(vp[0], vp[1], vp[2], vp[3]);
  G.BindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
  return err;
}

/* The present hook: on the thread whose GL context it is. */
static void present(void) {
  if (g_state < 0)
    return;
  Bar bar[2];
  const int n = find_bars(bar);
  static Bar last;
  if (n && memcmp(&last, &bar[0], sizeof last)) {
    last = bar[0];
    debugPrintf("[art] window %dx%d, the game's surface %dx%d: bars of %dx%d\n", g_w, g_h, *g_app_w, *g_app_h,
                bar[0].w, bar[0].h);
  }
  if (!n)
    return;
  if (!g_state) {
    g_state = -1;
    if (!gl_ready() || !(g_prog = make_program()) || !(g_tex = upload())) {
      debugPrintf("[art] the picture's GL did not start: the bars stay black\n");
      return;
    }
    g_state = 1;
  }
  const GLenum err = draw_bars(bar, n);
  if (err) {
    debugPrintf("[art] GL error 0x%x: the bars stay black\n", (unsigned)err);
    g_state = -1;
  }
}

void qr_art_init(void) {
  qr_window(&g_w, &g_h);
  g_app_w = (const int *)qr_runner_symbol("g_ApplicationWidth");
  g_app_h = (const int *)qr_runner_symbol("g_ApplicationHeight");
  g_keep_aspect = (const uint8_t *)qr_runner_symbol("g_KeepAspectRatio");
  if (!g_app_w || !g_app_h || !g_keep_aspect) {
    debugPrintf("[art] not the runner this port knows: the bars stay black\n");
    return;
  }
  dcr_present_hook = present;
}
