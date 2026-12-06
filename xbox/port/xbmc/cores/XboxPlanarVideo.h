// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <GL/gl.h>
#include <cstdint>

struct XboxPlanarPicture
{
  const uint8_t* data[3];
  int linesize[3];
  int width, height;
  bool fullRange, bt709;
};

// Three single-channel textures retain the decoder's 4:2:0 samples. NV2A's
// register combiners apply the YUV matrix after filtering those textures.
class CXboxPlanarVideo
{
public:
  bool Allocated() const { return m_planes[0] != 0; }

  void Release()
  {
    if (Allocated()) glDeleteTextures(3, m_planes);
    for (auto& plane : m_planes) plane = 0;
  }

  bool Draw(const XboxPlanarPicture* frame, float x, float y, float w, float h, unsigned alpha)
  {
    const bool allocate = !Allocated();
    if (allocate && !frame) return false;
    if (allocate) glGenTextures(3, m_planes);
    GLint alignment = 4, rowLength = 0;
    if (frame)
    {
      glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
      glGetIntegerv(GL_UNPACK_ROW_LENGTH, &rowLength);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      m_full = frame->fullRange;
      m_hd = frame->bt709;
    }
    for (int i = 0; i < 3; ++i)
    {
      glActiveTexture(GL_TEXTURE0 + i);
      glBindTexture(GL_TEXTURE_2D, m_planes[i]);
      glEnable(GL_TEXTURE_2D);
      if (!frame) continue;
      const int width = i ? (frame->width + 1) / 2 : frame->width;
      const int height = i ? (frame->height + 1) / 2 : frame->height;
      glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[i]);
      if (allocate)
      {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE8, width, height, 0,
                     GL_LUMINANCE, GL_UNSIGNED_BYTE, frame->data[i]);
      }
      else
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height,
                        GL_LUMINANCE, GL_UNSIGNED_BYTE, frame->data[i]);
    }
    if (frame)
    {
      glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
    }
    glEnable(GL_REGISTER_COMBINERS_NV);
    glEnable(GL_PER_STAGE_CONSTANTS_NV);
    glCombinerParameteriNV(GL_NUM_GENERAL_COMBINERS_NV, 3);
    // Expand on texture reads maps 0..1 to -1..1. Keep half scale until the
    // final stage so the blue chroma coefficient fits the constant register.
    const float kr = m_hd ? 0.2126f : 0.299f;
    const float kb = m_hd ? 0.0722f : 0.114f;
    const float kg = 1 - kr - kb;
    const float cs = m_full ? 1.f : 255.f / 224;
    const float ys = m_full ? 1.f : 255.f / 219;
    const float ub = 2 * (1-kb)*cs, vr = 2*(1-kr)*cs;
    const float ug = -kb/kg*ub, vg = -kr/kg*vr;
    const GLfloat u[4] = {0.5f, 0.5f+ug/8, 0.5f+ub/8, 1};
    const GLfloat v[4] = {0.5f+vr/8, 0.5f+vg/8, 0.5f, 1};
    const GLfloat luma[4] = {ys/2, ys/2, ys/2, 1};
    const float offset = m_full ? 0 : -16.f/255*ys;
    const GLfloat bias[4] = {0.5f+(offset-vr/510)/4, 0.5f+(offset-(ug+vg)/510)/4,
                             0.5f+(offset-ub/510)/4, 1};
    glCombinerStageParameterfvNV(GL_COMBINER0_NV, GL_CONSTANT_COLOR0_NV, u);
    glCombinerStageParameterfvNV(GL_COMBINER0_NV, GL_CONSTANT_COLOR1_NV, v);
    glCombinerStageParameterfvNV(GL_COMBINER1_NV, GL_CONSTANT_COLOR0_NV, luma);
    glCombinerStageParameterfvNV(GL_COMBINER2_NV, GL_CONSTANT_COLOR0_NV, bias);
    Stage(GL_COMBINER0_NV, GL_TEXTURE1, GL_EXPAND_NORMAL_NV, GL_CONSTANT_COLOR0_NV, GL_EXPAND_NORMAL_NV,
          GL_TEXTURE2, GL_EXPAND_NORMAL_NV, GL_CONSTANT_COLOR1_NV, GL_EXPAND_NORMAL_NV, GL_NONE);
    Stage(GL_COMBINER1_NV, GL_TEXTURE0, GL_UNSIGNED_IDENTITY_NV, GL_CONSTANT_COLOR0_NV, GL_UNSIGNED_IDENTITY_NV,
          GL_SPARE0_NV, GL_SIGNED_IDENTITY_NV, GL_ZERO, GL_UNSIGNED_INVERT_NV, GL_NONE);
    Stage(GL_COMBINER2_NV, GL_SPARE0_NV, GL_SIGNED_IDENTITY_NV, GL_ZERO, GL_UNSIGNED_INVERT_NV,
          GL_CONSTANT_COLOR0_NV, GL_EXPAND_NORMAL_NV, GL_ZERO, GL_UNSIGNED_INVERT_NV, GL_SCALE_BY_TWO_NV);
    for (GLenum var = GL_VARIABLE_A_NV; var <= GL_VARIABLE_F_NV; ++var)
      glFinalCombinerInputNV(var, var == GL_VARIABLE_D_NV ? GL_SPARE0_NV : GL_ZERO, GL_UNSIGNED_IDENTITY_NV, GL_RGB);
    glFinalCombinerInputNV(GL_VARIABLE_G_NV, GL_PRIMARY_COLOR_NV, GL_UNSIGNED_IDENTITY_NV, GL_ALPHA);
    glColor4ub(255,255,255,alpha);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    Vertex(0,0,x,y); Vertex(1,0,x+w,y); Vertex(1,1,x+w,y+h); Vertex(0,1,x,y+h);
    glEnd();
    glDisable(GL_PER_STAGE_CONSTANTS_NV);
    glDisable(GL_REGISTER_COMBINERS_NV);
    for (int i = 2; i >= 0; --i)
    {
      glActiveTexture(GL_TEXTURE0+i);
      glBindTexture(GL_TEXTURE_2D, 0);
      glDisable(GL_TEXTURE_2D);
    }
    return glGetError() == GL_NO_ERROR;
  }

private:
  static void Vertex(float u, float v, float x, float y)
  {
    glMultiTexCoord2f(GL_TEXTURE0,u,v);
    glMultiTexCoord2f(GL_TEXTURE1,u,v);
    glMultiTexCoord2f(GL_TEXTURE2,u,v);
    glVertex3f(x,y,0);
  }
  static void Stage(GLenum s, GLenum a, GLenum am, GLenum b, GLenum bm,
                    GLenum c, GLenum cm, GLenum d, GLenum dm, GLenum scale)
  {
    glCombinerInputNV(s, GL_RGB, GL_VARIABLE_A_NV, a, am, GL_RGB);
    glCombinerInputNV(s, GL_RGB, GL_VARIABLE_B_NV, b, bm, GL_RGB);
    glCombinerInputNV(s, GL_RGB, GL_VARIABLE_C_NV, c, cm, GL_RGB);
    glCombinerInputNV(s, GL_RGB, GL_VARIABLE_D_NV, d, dm, GL_RGB);
    glCombinerOutputNV(s, GL_RGB, GL_DISCARD_NV, GL_DISCARD_NV, GL_SPARE0_NV, scale, GL_NONE, GL_FALSE, GL_FALSE, GL_FALSE);
    glCombinerOutputNV(s, GL_ALPHA, GL_DISCARD_NV, GL_DISCARD_NV, GL_DISCARD_NV, GL_NONE, GL_NONE, GL_FALSE, GL_FALSE, GL_FALSE);
  }
  GLuint m_planes[3]{};
  bool m_full{}, m_hd{};
};
