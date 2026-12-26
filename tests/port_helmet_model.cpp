// SPDX-License-Identifier: GPL-3.0-or-later
// Samus's helmet cut out of a suit (platform/include/port_helmet_model.h): a made-up suit of a few
// triangles, and with a folder of the disc's own files (<name>.CMDL, .CSKR, .CINF) every suit. And
// the visor's glass made solid: a made-up one, and the disc's from the same folder (<name>.VISOR).
#include "port_helmet_model.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
using Bytes = std::vector< uint8_t >;
using namespace PortHelmetModel::detail;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "port_helmet_model: %s\n", what);
    std::abort();
  }
}
void Add32(Bytes& d, uint32_t v) {
  for (int i = 3; i >= 0; --i)
    d.push_back(uint8_t(v >> (8 * i)));
}
void AddF(Bytes& d, float v) {
  Add32(d, 0);
  PutF(d, d.size() - 4, v);
}
void AddName(Bytes& d, const char* name, uint32_t bone) {
  while (*name)
    d.push_back(uint8_t(*name++));
  d.push_back(0);
  Add32(d, bone);
}

// Bones: 3 the root, 5 the neck, 6 the head on it, 7 an eye on the head, 9 the visor's locator.
Bytes Skeleton(const char* headName) {
  Bytes d;
  const struct {
    uint32_t bone, parent;
    float z;
    std::vector< uint32_t > children;
  } bones[] = {{3, 2, 0.f, {5}}, {5, 3, 1.f, {6}}, {6, 5, 2.f, {7, 9}}, {7, 6, 2.5f, {}}, {9, 6, 3.f, {}}};
  Add32(d, 5);
  for (const auto& bone : bones) {
    Add32(d, bone.bone);
    Add32(d, bone.parent);
    AddF(d, 0.f);
    AddF(d, bone.bone == 9 ? 0.5f : 0.f);
    AddF(d, bone.z);
    Add32(d, uint32_t(bone.children.size()));
    for (const uint32_t child : bone.children)
      Add32(d, child);
  }
  Add32(d, 5);
  for (const uint32_t bone : {3, 5, 6, 7, 9})
    Add32(d, bone);
  Add32(d, 4);
  AddName(d, "Neck_1", 5);
  AddName(d, headName, 6);
  AddName(d, "L_eye", 7);
  AddName(d, "VISOR_LCTR", 9);
  return d;
}

// Vertices 0 and 1 on the neck, 2 to 4 on the head (4 only mostly), 5 to 7 on the eye.
Bytes Skin() {
  Bytes d;
  Add32(d, 4);
  const auto run = [&](std::vector< std::pair< uint32_t, float > > bones, uint32_t vertices) {
    Add32(d, uint32_t(bones.size()));
    for (const auto& bone : bones) {
      Add32(d, bone.first);
      AddF(d, bone.second);
    }
    Add32(d, vertices);
  };
  run({{5, 1.f}}, 2);
  run({{6, 1.f}}, 2);
  run({{5, 0.25f}, {6, 0.75f}}, 1);
  run({{7, 1.f}}, 3);
  return d;
}

Bytes Surface(uint32_t material, const std::vector< std::pair< int, std::vector< int > > >& shapes) {
  Bytes d(44);
  Put32(d, 12, material);
  Pad(d);
  const size_t start = d.size();
  for (const auto& shape : shapes) {
    d.push_back(uint8_t(shape.first));
    d.push_back(0);
    d.push_back(uint8_t(shape.second.size()));
    for (const int vertex : shape.second) {
      d.push_back(0);
      d.push_back(uint8_t(vertex));
      d.push_back(0); // its normal
      d.push_back(uint8_t(vertex));
    }
  }
  Pad(d);
  Put32(d, 16, 0x80000000 | uint32_t(d.size() - start));
  return d;
}

Bytes Model() {
  Bytes materials;
  Add32(materials, 0); // no textures
  Add32(materials, 2);
  Add32(materials, 12);
  Add32(materials, 24);
  for (int i = 0; i < 2; ++i) {
    Add32(materials, 0);               // flags
    Add32(materials, 0);               // textures
    Add32(materials, 3 << 0 | 3 << 2); // position and normal, both by 16-bit index
  }
  Pad(materials);
  Bytes positions;
  for (int i = 0; i < 8; ++i) {
    AddF(positions, float(i));
    AddF(positions, 1.f);
    AddF(positions, float(i) * 0.5f);
  }
  Pad(positions);
  std::vector< Bytes > parts = {materials, positions, Bytes(64), Bytes(), Bytes()};
  // A strip from the neck into the head (its last triangle stays) with a list whose middle triangle
  // is the head's, a surface with nothing of the head, and the face with its own material: the eye,
  // and a cheek that only the head holds.
  const std::vector< Bytes > surfaces = {
      Surface(0, {{0x98, {0, 1, 2, 3, 4}}, {0x90, {0, 1, 2, 4, 3, 2, 1, 2, 3}}}), Surface(0, {{0x90, {0, 1, 2}}}),
      Surface(1, {{0x90, {5, 6, 7}}}), Surface(1, {{0x90, {2, 3, 4}}})};
  Bytes table;
  Add32(table, uint32_t(surfaces.size()));
  uint32_t end = 0;
  for (const Bytes& surface : surfaces)
    Add32(table, end += uint32_t(surface.size()));
  Pad(table);
  parts.push_back(table);
  parts.insert(parts.end(), surfaces.begin(), surfaces.end());
  Bytes d;
  Add32(d, 0xDEADBABE);
  Add32(d, 2);
  Add32(d, 3); // with a skin, short normals
  for (int i = 0; i < 6; ++i)
    AddF(d, float(i));
  Add32(d, uint32_t(parts.size()));
  Add32(d, 1);
  for (const Bytes& part : parts)
    Add32(d, uint32_t(part.size()));
  Pad(d);
  for (const Bytes& part : parts)
    d.insert(d.end(), part.begin(), part.end());
  return d;
}

// Three materials: glass with two constant colors, a reflection added over it, solid paint.
Bytes Visor(uint32_t glassBlend) {
  Bytes materials;
  Add32(materials, 1); // a texture
  Add32(materials, 0x1234);
  Add32(materials, 3);
  std::vector< Bytes > each(3);
  const uint32_t blends[] = {glassBlend, 0x00010001, 0x00000001};
  for (size_t i = 0; i < each.size(); ++i) {
    Add32(each[i], i == 1 ? 0x10 : 0x18); // sorted, and but for the reflection with constant colors
    Add32(each[i], 1);
    Add32(each[i], 0);          // its texture
    Add32(each[i], 3 | 3 << 2); // position and normal
    Add32(each[i], uint32_t(i)); // its group
    if (i != 1) {
      Add32(each[i], 2);
      Add32(each[i], 0xffffff45);
      Add32(each[i], 0x20406080);
    }
    Add32(each[i], blends[i]);
  }
  uint32_t end = 0;
  for (const Bytes& material : each)
    Add32(materials, end += uint32_t(material.size()));
  for (const Bytes& material : each)
    materials.insert(materials.end(), material.begin(), material.end());
  Pad(materials);
  Bytes d;
  Add32(d, 0xDEADBABE);
  Add32(d, 2);
  Add32(d, 2);
  for (int i = 0; i < 6; ++i)
    AddF(d, float(i));
  Add32(d, 1);
  Add32(d, 1);
  Add32(d, uint32_t(materials.size()));
  Pad(d);
  d.insert(d.end(), materials.begin(), materials.end());
  return d;
}

// The bytes that differ, all of which must be an alpha made whole.
size_t MadeWhole(const Bytes& before, const Bytes& after) {
  Check(before.size() == after.size(), "as long as it was");
  size_t changed = 0;
  for (size_t i = 0; i < before.size(); ++i) {
    if (before[i] == after[i])
      continue;
    Check(after[i] == 0xff && i % 4 == 3, "only an alpha changes");
    ++changed;
  }
  return changed;
}

std::vector< Bytes > Parts(const Bytes& model) {
  std::vector< Bytes > out;
  size_t at = (44 + size_t(U32(model, 36)) * 4 + 31) & ~size_t(31);
  for (uint32_t i = 0; i < U32(model, 36); ++i) {
    const size_t size = U32(model, 44 + i * 4);
    Check(at + size <= model.size(), "a part past the end");
    out.emplace_back(model.begin() + at, model.begin() + at + size);
    at += size;
  }
  Check(at == model.size(), "the parts fill the model");
  return out;
}

Bytes File(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator< char >(in), {});
}
} // namespace

int main(int argc, char** argv) {
  Bytes out;
  Check(PortHelmetModel::Cut(Model(), Skin(), Skeleton("Head_1"), out), "cut");
  const std::vector< Bytes > parts = Parts(out);
  Check(parts.size() == 7, "one surface is left");
  Check(U32(out, 8) == 2, "it has no skin any more");
  Check(U32(parts[5], 0) == 1 && U32(parts[5], 4) == parts[6].size(), "the surfaces' ends");
  Check(U32(parts[6], 12) == 0, "and it is not the face");
  // Triangles 2 3 4 of the strip and 4 3 2 of the list, each corner as it was.
  const Bytes& surface = parts[6];
  const size_t start = (0x4b + size_t(U32(surface, 28))) & ~size_t(31);
  Check(start + (U32(surface, 16) & 0x7fffffff) == surface.size() && (U32(surface, 16) >> 31) == 1,
        "the list's length");
  Check(surface[start] == 0x90 && U16(surface, start + 1) == 6, "two triangles");
  const int want[] = {2, 3, 4, 4, 3, 2};
  for (int i = 0; i < 6; ++i)
    Check(U16(surface, start + 3 + i * 4) == uint32_t(want[i]) && U16(surface, start + 5 + i * 4) == uint32_t(want[i]),
          "its corners");
  // Moved to the visor's locator at (0, 0.5, 3), with its own box.
  Check(F32(parts[1], 2 * 12) == 2.f && F32(parts[1], 2 * 12 + 4) == 0.5f && F32(parts[1], 2 * 12 + 8) == -2.f,
        "moved to the visor");
  Check(F32(out, 12) == 2.f && F32(out, 24) == 4.f && F32(out, 20) == -2.f && F32(out, 32) == -1.f, "its box");

  // Files that are something else: refused, with nothing left over.
  Check(!PortHelmetModel::Cut(Model(), Skin(), Skeleton("Hand_1"), out) && out.empty(), "no head");
  Bytes broken = Model();
  broken.resize(broken.size() - 40);
  Check(!PortHelmetModel::Cut(broken, Skin(), Skeleton("Head_1"), out) && out.empty(), "a model cut short");
  Bytes skin = Skin();
  skin.resize(skin.size() - 10);
  Check(!PortHelmetModel::Cut(Model(), skin, Skeleton("Head_1"), out), "a skin cut short");
  Check(!PortHelmetModel::Cut({}, {}, {}, out), "nothing at all");

  // The glass's two alphas, and nothing of the other materials.
  Bytes glass = Visor(0x00050004);
  Check(PortHelmetModel::SolidGlass(glass, out) && MadeWhole(glass, out) == 2, "solid glass");
  Check(!PortHelmetModel::SolidGlass(Visor(0x00000001), out) && out.empty(), "no glass");
  glass.resize(80);
  Check(!PortHelmetModel::SolidGlass(glass, out) && out.empty(), "a visor cut short");
  Check(!PortHelmetModel::SolidGlass({}, out), "no visor");

  for (int i = 1; i < argc; ++i) {
    for (const auto& file : std::filesystem::directory_iterator(argv[i])) {
      std::filesystem::path path = file.path();
      if (path.extension() == ".VISOR") {
        const Bytes visor = File(path);
        Check(PortHelmetModel::SolidGlass(visor, out) && MadeWhole(visor, out) == 1, "a visor of the disc's");
        std::printf("%s: solid\n", path.stem().string().c_str());
      }
      if (path.extension() != ".CMDL")
        continue;
      const Bytes model = File(path);
      Check(PortHelmetModel::Cut(model, File(path.replace_extension(".CSKR")), File(path.replace_extension(".CINF")),
                                 out),
            "a suit of the disc's");
      const std::vector< Bytes > cut = Parts(out);
      std::printf("%s: %zu bytes of %zu, %zu surfaces, box %.3f %.3f %.3f to %.3f %.3f %.3f\n",
                  path.stem().string().c_str(), out.size(), model.size(), cut.size() - U32(out, 40) - 5, F32(out, 12),
                  F32(out, 16), F32(out, 20), F32(out, 24), F32(out, 28), F32(out, 32));
      Check(F32(out, 24) - F32(out, 12) > 0.2f && F32(out, 24) - F32(out, 12) < 0.35f, "a helmet's width");
      if (argc == 2) {
        std::ofstream(path.replace_extension(".HELMET"), std::ios::binary)
            .write(reinterpret_cast< const char* >(out.data()), std::streamsize(out.size()));
      }
    }
  }
  return 0;
}
