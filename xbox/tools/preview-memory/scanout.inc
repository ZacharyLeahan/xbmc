void QaSnapshot(int cycle, int phase)
{
  // SD XODK scanout in a 64 MiB xemu guest, with a 768-pixel pitch.
  constexpr unsigned pitch = 768;
  const unsigned address = *reinterpret_cast<volatile unsigned*>(0xfd600800);
  if (!address || address > 0x4000000 - pitch * 480 * 4)
    return;
  const auto* frame = reinterpret_cast<const volatile unsigned*>(0x80000000u | address);
  char name[90];
  snprintf(name, sizeof(name), "E:\\Kodi-Omega-Parity\\snap%02d-%d.rgb", cycle, phase);
  FILE* file = fopen(name, "wb");
  if (!file)
    return;
  unsigned char row[180 * 3];
  for (int y = 0; y < 120; ++y)
  {
    for (int x = 0; x < 180; ++x)
    {
      const unsigned pixel = frame[y * 4 * pitch + x * 4];
      row[x * 3] = pixel >> 16;
      row[x * 3 + 1] = pixel >> 8;
      row[x * 3 + 2] = pixel;
    }
    fwrite(row, 1, sizeof(row), file);
  }
  fclose(file);
}
