// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// PrimedGun: Samus's helmet as a model of its own, for the pause menu's VR Options. The disc has
// none: it is cut, when it is asked for, out of the suit the inventory shows. Each triangle whose
// corners are held by the head's bone, or by one of the bones on it, is the helmet or the face in
// it. The bones on the head's move only the face (its eyes, lids and brows), and the face has a
// material of its own: what is drawn with it is left out, as an empty helmet has none. The rest
// is moved so that the visor's locator, where the inventory draws the visor's glass, is its origin.
//
// Nothing of the game's model is in here, only how its files are laid out.
namespace PortHelmetModel {
namespace detail {
using Bytes = std::vector< uint8_t >;

inline uint32_t U32(const Bytes& d, size_t at) {
  if (at > d.size() || d.size() - at < 4)
    throw std::runtime_error("helmet bounds");
  return uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 | uint32_t(d[at + 2]) << 8 | d[at + 3];
}
inline uint32_t U16(const Bytes& d, size_t at) {
  if (at > d.size() || d.size() - at < 2)
    throw std::runtime_error("helmet bounds");
  return uint32_t(d[at]) << 8 | d[at + 1];
}
inline float F32(const Bytes& d, size_t at) {
  const uint32_t bits = U32(d, at);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}
inline void Put32(Bytes& d, size_t at, uint32_t value) {
  U32(d, at);
  for (unsigned i = 0; i < 4; ++i)
    d[at + i] = uint8_t(value >> (24 - 8 * i));
}
inline void PutF(Bytes& d, size_t at, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  Put32(d, at, bits);
}
inline void Pad(Bytes& d) { d.resize((d.size() + 31) & ~size_t(31)); }

// The skeleton: the head's bone, the bones on it, and where the visor's locator is.
struct Head {
  uint32_t bone = 0;
  std::map< uint32_t, bool > bones; // the head's too
  std::array< float, 3 > visor{};
};
inline Head FindHead(const Bytes& skeleton) {
  std::map< uint32_t, uint32_t > parents;
  std::map< uint32_t, std::array< float, 3 > > places;
  size_t at = 4;
  const uint32_t count = U32(skeleton, 0);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t bone = U32(skeleton, at);
    parents[bone] = U32(skeleton, at + 4);
    places[bone] = {F32(skeleton, at + 8), F32(skeleton, at + 12), F32(skeleton, at + 16)};
    at += 24 + size_t(U32(skeleton, at + 20)) * 4;
  }
  at += 4 + size_t(U32(skeleton, at)) * 4; // the order to build them in
  const uint32_t names = U32(skeleton, at);
  at += 4;
  uint32_t head = 0, visor = 0;
  bool hasHead = false, hasVisor = false;
  for (uint32_t i = 0; i < names; ++i) {
    std::string name;
    while (at < skeleton.size() && skeleton[at] != 0)
      name.push_back(char(skeleton[at++]));
    const uint32_t bone = U32(skeleton, ++at);
    at += 4;
    if (name == "Head_1") {
      head = bone;
      hasHead = true;
    } else if (name == "VISOR_LCTR") {
      visor = bone;
      hasVisor = true;
    }
  }
  if (!hasHead || !hasVisor || places.count(visor) == 0)
    throw std::runtime_error("helmet bones");
  Head out;
  out.bone = head;
  out.visor = places[visor];
  for (const auto& entry : parents) {
    uint32_t bone = entry.first;
    for (size_t depth = 0; depth <= parents.size(); ++depth) {
      if (bone == head) {
        out.bones[entry.first] = true;
        break;
      }
      const auto up = parents.find(bone);
      if (up == parents.end() || up->second == bone)
        break;
      bone = up->second;
    }
  }
  return out;
}

// What holds each vertex, by the skin's runs of vertices with their bones and weights.
enum class Held : uint8_t { Elsewhere, Head, Face };
inline std::vector< Held > HeldVertices(const Bytes& skin, const Head& head) {
  std::vector< Held > out;
  size_t at = 4;
  const uint32_t runs = U32(skin, 0);
  for (uint32_t run = 0; run < runs; ++run) {
    const uint32_t bones = U32(skin, at);
    at += 4;
    if (bones == 0 || bones > 8)
      throw std::runtime_error("helmet skin");
    float weight = 0.f, face = 0.f;
    for (uint32_t i = 0; i < bones; ++i, at += 8) {
      if (head.bones.count(U32(skin, at)) == 0)
        continue;
      weight += F32(skin, at + 4);
      if (U32(skin, at) != head.bone)
        face += F32(skin, at + 4);
    }
    const uint32_t vertices = U32(skin, at);
    at += 4;
    if (vertices > 0xffff)
      throw std::runtime_error("helmet skin");
    out.insert(out.end(), vertices,
               face > 0.5f ? Held::Face : weight > 0.5f ? Held::Head : Held::Elsewhere);
  }
  return out;
}

// The bytes one corner takes in a display list, and how wide its position's index is.
struct Corner {
  size_t matrices = 0, position = 0, size = 0;
};
inline std::vector< Corner > Corners(const Bytes& materials) {
  size_t at = 4 + size_t(U32(materials, 0)) * 4;
  const uint32_t count = U32(materials, at);
  const size_t ends = at + 4, first = ends + size_t(count) * 4;
  std::vector< Corner > out;
  for (uint32_t i = 0; i < count; ++i) {
    const size_t material = first + (i != 0 ? U32(materials, ends + (i - 1) * 4) : 0);
    const uint32_t format = U32(materials, material + 8 + size_t(U32(materials, material + 4)) * 4);
    Corner corner;
    for (unsigned bit = 24; bit < 32; ++bit)
      corner.matrices += format >> bit & 1;
    corner.size = corner.matrices;
    for (unsigned attribute = 0; attribute < 12; ++attribute) {
      const uint32_t type = format >> (2 * attribute) & 3;
      if (type == 1)
        throw std::runtime_error("helmet corner");
      const size_t width = type == 0 ? 0 : type == 2 ? 1 : 2;
      if (attribute == 0)
        corner.position = width;
      corner.size += width;
    }
    if (corner.position == 0)
      throw std::runtime_error("helmet corner");
    out.push_back(corner);
  }
  return out;
}
} // namespace detail

// False, with `out` empty, when the suit's files are not laid out as the disc's are.
inline bool Cut(const std::vector< uint8_t >& model, const std::vector< uint8_t >& skin,
                const std::vector< uint8_t >& skeleton, std::vector< uint8_t >& out) {
  using namespace detail;
  out.clear();
  try {
    const Head head = FindHead(skeleton);
    const std::vector< Held > held = HeldVertices(skin, head);

    // The model: a header, then its parts: material sets, positions, normals, colors, texture
    // coordinates (and short ones), the surfaces' ends, the surfaces.
    const size_t parts = U32(model, 36), sets = U32(model, 40);
    if (U32(model, 0) != 0xDEADBABE || sets == 0 || parts < sets + 6 || parts > 4096)
      return false;
    std::vector< Bytes > part;
    size_t at = (44 + parts * 4 + 31) & ~size_t(31);
    for (size_t i = 0; i < parts; ++i) {
      const size_t size = U32(model, 44 + i * 4);
      if (at > model.size() || size > model.size() - at)
        return false;
      part.emplace_back(model.begin() + at, model.begin() + at + size);
      at += size;
    }
    const size_t ends = sets + 4 + ((U32(model, 8) & 4) != 0 ? 1 : 0);
    if (ends >= parts || U32(part[ends], 0) != parts - ends - 1)
      return false;
    const std::vector< Corner > corners = Corners(part[0]);
    Bytes& positions = part[sets];
    if (held.size() * 12 > positions.size())
      return false;

    // Each surface's triangles that the head holds, and the materials the face is drawn with.
    struct Kept {
      const Bytes* surface;
      uint32_t material;
      size_t start;
      uint8_t format;
      Bytes triangles; // corner after corner, three by three
      std::vector< size_t > vertices;
    };
    std::vector< Kept > kept;
    std::map< uint32_t, bool > faces;
    for (size_t i = ends + 1; i < parts; ++i) {
      const Bytes& surface = part[i];
      const uint32_t material = U32(surface, 12);
      if (material >= corners.size())
        return false;
      const Corner& corner = corners[material];
      size_t read = (0x4b + size_t(U32(surface, 28))) & ~size_t(31);
      const size_t start = read;
      const size_t end = read + (U32(surface, 16) & 0x7fffffff);
      if (end > surface.size())
        return false;
      Kept keep{&surface, material, start, 0, {}, {}};
      while (read < end && surface[read] != 0) {
        const uint8_t opcode = surface[read];
        const size_t count = U16(surface, read + 1);
        read += 3;
        if (count * corner.size > end - read)
          return false;
        keep.format = opcode & 7;
        const auto vertex = [&](size_t which) {
          const size_t p = read + which * corner.size + corner.matrices;
          return size_t(corner.position == 1 ? surface[p] : U16(surface, p));
        };
        const auto triangle = [&](size_t a, size_t b, size_t c) {
          for (const size_t which : {a, b, c})
            if (vertex(which) >= held.size() || held[vertex(which)] == Held::Elsewhere)
              return;
          for (const size_t which : {a, b, c}) {
            const auto from = surface.begin() + read + which * corner.size;
            keep.triangles.insert(keep.triangles.end(), from, from + corner.size);
            keep.vertices.push_back(vertex(which));
            if (held[vertex(which)] == Held::Face)
              faces[material] = true;
          }
        };
        switch (opcode & 0xf8) {
        case 0x90:
          for (size_t j = 0; j + 2 < count; j += 3)
            triangle(j, j + 1, j + 2);
          break;
        case 0x98:
          for (size_t j = 0; j + 2 < count; ++j)
            triangle(j + (j & 1), j + 1 - (j & 1), j + 2);
          break;
        case 0xa0:
          for (size_t j = 1; j + 1 < count; ++j)
            triangle(0, j, j + 1);
          break;
        case 0x80:
          for (size_t j = 0; j + 3 < count; j += 4) {
            triangle(j, j + 1, j + 2);
            triangle(j, j + 2, j + 3);
          }
          break;
        default:
          return false;
        }
        read += count * corner.size;
      }
      if (!keep.vertices.empty())
        kept.push_back(std::move(keep));
    }

    std::vector< Bytes > surfaces;
    std::array< float, 3 > low{}, high{};
    bool any = false;
    for (const Kept& keep : kept) {
      if (faces.count(keep.material) != 0)
        continue;
      for (const size_t vertex : keep.vertices) {
        for (size_t axis = 0; axis < 3; ++axis) {
          const float value = F32(positions, vertex * 12 + axis * 4) - head.visor[axis];
          low[axis] = any ? std::min(low[axis], value) : value;
          high[axis] = any ? std::max(high[axis], value) : value;
        }
        any = true;
      }
      Bytes built(keep.surface->begin(), keep.surface->begin() + keep.start);
      const size_t size = corners[keep.material].size;
      const size_t total = keep.vertices.size(), batch = 0xffff / 3 * 3;
      for (size_t from = 0; from < total; from += batch) {
        const size_t count = std::min(batch, total - from);
        built.push_back(uint8_t(0x90 | keep.format));
        built.push_back(uint8_t(count >> 8));
        built.push_back(uint8_t(count));
        built.insert(built.end(), keep.triangles.begin() + from * size,
                     keep.triangles.begin() + (from + count) * size);
      }
      Pad(built);
      Put32(built, 16, (U32(*keep.surface, 16) & 0x80000000) | uint32_t(built.size() - keep.start));
      surfaces.push_back(std::move(built));
    }
    if (surfaces.empty())
      return false;

    for (size_t p = 0; p + 12 <= held.size() * 12; p += 12)
      for (size_t axis = 0; axis < 3; ++axis)
        PutF(positions, p + axis * 4, F32(positions, p + axis * 4) - head.visor[axis]);

    part.resize(ends);
    Bytes table(4 + surfaces.size() * 4);
    Put32(table, 0, uint32_t(surfaces.size()));
    uint32_t end = 0;
    for (size_t i = 0; i < surfaces.size(); ++i)
      Put32(table, 4 + i * 4, end += uint32_t(surfaces[i].size()));
    Pad(table);
    part.push_back(std::move(table));
    for (Bytes& surface : surfaces)
      part.push_back(std::move(surface));

    Bytes built(model.begin(), model.begin() + 44);
    Put32(built, 8, U32(model, 8) & ~uint32_t(1)); // no skin any more
    for (size_t axis = 0; axis < 3; ++axis) {
      PutF(built, 12 + axis * 4, low[axis]);
      PutF(built, 24 + axis * 4, high[axis]);
    }
    Put32(built, 36, uint32_t(part.size()));
    built.resize(44 + part.size() * 4);
    for (size_t i = 0; i < part.size(); ++i)
      Put32(built, 44 + i * 4, uint32_t(part[i].size()));
    Pad(built);
    for (const Bytes& bytes : part)
      built.insert(built.end(), bytes.begin(), bytes.end());
    out = std::move(built);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

// The visor's glass, which the inventory draws over the face, as solid glass: the helmet is empty
// behind it. How solid it is, is the alpha of its material's constant colors, about a quarter on the
// disc; the reflection added over it is a material of its own and stays as it is. False, with `out`
// empty, when the model has no such glass.
inline bool SolidGlass(const std::vector< uint8_t >& model, std::vector< uint8_t >& out) {
  using namespace detail;
  out.clear();
  try {
    const size_t parts = U32(model, 36);
    if (U32(model, 0) != 0xDEADBABE || U32(model, 40) != 1 || parts == 0 || parts > 4096)
      return false;
    const size_t set = (44 + parts * 4 + 31) & ~size_t(31);
    size_t at = set + 4 + size_t(U32(model, set)) * 4; // past the textures
    const uint32_t count = U32(model, at);
    const size_t ends = at + 4, first = ends + size_t(count) * 4;
    Bytes built = model;
    bool any = false;
    for (uint32_t i = 0; i < count; ++i) {
      at = first + (i != 0 ? U32(model, ends + (i - 1) * 4) : 0);
      const bool constants = (U32(model, at) & 8) != 0;
      at += 8 + size_t(U32(model, at + 4)) * 4 + 8; // past its textures, vertex format and group
      if (!constants)
        continue;
      const uint32_t colors = U32(model, at);
      if (colors == 0 || colors > 4 || U32(model, at + 4 + size_t(colors) * 4) != 0x00050004)
        continue; // not blended over what is behind it by its alpha
      for (uint32_t color = 0; color < colors; ++color)
        built[at + 4 + size_t(color) * 4 + 3] = 0xff;
      any = true;
    }
    if (any)
      out = std::move(built);
    return any;
  } catch (const std::exception&) {
    return false;
  }
}
} // namespace PortHelmetModel
