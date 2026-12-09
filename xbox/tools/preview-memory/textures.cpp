#include "engines/opengl/state/state.h"
#include "engines/opengl/texture/textures.h"

unsigned QaTextureBytes()
{
  auto* context = xodk::graphics::gl::CurrentContext();
  if (!context)
    return 0;

  unsigned bytes = 0;
  auto countStorage = [&](const auto& texture)
  {
    if (texture && texture->storage.memory)
      bytes += texture->storage.bytes;
  };
  for (const auto& entry : context->objects.textures)
    countStorage(entry.second);
  for (const auto& texture : context->objects.defaultTextures)
    countStorage(texture);
  return bytes;
}
