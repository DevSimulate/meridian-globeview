#include "render/TerrainMesh.h"

namespace gv {

namespace {

  // We use skirts here as the crack fix path because buildMesh is unaware of neighbouring meshes:
  // no neighbor LOD information is required to hide high/low LOD seam gaps.
  float autoSkirtDepthMeters(const BBox& area, int n) {
    if (n < 1) return 0.0f;

    const double lngStep = (area.maxLng - area.minLng) / n;
    const double latStep = (area.maxLat - area.minLat) / n;

    const LatLng c00{ area.minLat, area.minLng };
    const LatLng c01{ area.minLat, area.minLng + lngStep };
    const LatLng c10{ area.minLat + latStep, area.minLng };

    const Vec3d p00 = latLngToWorld(c00, 0.0);
    const Vec3d p01 = latLngToWorld(c01, 0.0);
    const Vec3d p10 = latLngToWorld(c10, 0.0);

    const Vec3d dx = p01 - p00;
    const Vec3d dy = p10 - p00;

    const double sx = std::sqrt(dx.x * dx.x + dx.y * dx.y + dx.z * dx.z);
    const double sy = std::sqrt(dy.x * dy.x + dy.y * dy.y + dy.z * dy.z);
    const double spacing = sx > sy ? sx : sy;

    double depth = spacing * 0.75;
    if (depth < 2.0) depth = 2.0;
    if (depth > 200.0) depth = 200.0;
    return static_cast<float>(depth);
  }

  void appendSkirtEdge(TerrainMeshData& mesh, const std::vector<std::uint32_t>& edge,
                      float skirtDepthMeters) {
    if (edge.size() < 2) return;

    const std::uint32_t skirtStart = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.reserve(mesh.vertices.size() + edge.size());
    mesh.indices.reserve(mesh.indices.size() + (edge.size() - 1) * 6);

    for (std::uint32_t top : edge) {
      TerrainVertex v = mesh.vertices[top];
      // World space in this codebase is Web Mercator (x/y) with elevation in z,
      // so skirt extrusion is "down" along -z. If coordinates become globe-
      // centered 3D, switch this to extrusion along the local inward normal.
      v.position.z -= skirtDepthMeters;
      mesh.vertices.push_back(v);
    }

    for (std::size_t i = 0; i + 1 < edge.size(); ++i) {
      const std::uint32_t t0 = edge[i];
      const std::uint32_t t1 = edge[i + 1];
      const std::uint32_t b0 = skirtStart + static_cast<std::uint32_t>(i);
      const std::uint32_t b1 = b0 + 1;
      mesh.indices.insert(mesh.indices.end(), { t0, t1, b0, t1, b1, b0 });
    }
  }
}

TerrainMeshData TerrainMesh::buildMesh(const BBox& area, int gridResolution,
                                       const HeightFn& height,
                                       float skirtDepthMeters) const {
  TerrainMeshData mesh;
  const int n = gridResolution < 1 ? 1 : gridResolution;

  const double lngStep = (area.maxLng - area.minLng) / n;
  const double latStep = (area.maxLat - area.minLat) / n;

  // Regular (n+1) x (n+1) grid of vertices, sampling the height field.
  mesh.vertices.reserve((n + 1) * (n + 1));
  for (int row = 0; row <= n; ++row) {
    for (int col = 0; col <= n; ++col) {
      LatLng c{ area.minLat + latStep * row, area.minLng + lngStep * col };
      double elev = height(c);
      Vec3d w = latLngToWorld(c, elev);
      mesh.vertices.push_back(TerrainVertex{ w.toFloat() });
    }
  }

  // Two triangles per cell.
  auto index = [n](int row, int col) { return static_cast<std::uint32_t>(row * (n + 1) + col); };
  mesh.indices.reserve(n * n * 6);
  for (int row = 0; row < n; ++row) {
    for (int col = 0; col < n; ++col) {
      std::uint32_t a = index(row,     col);
      std::uint32_t b = index(row,     col + 1);
      std::uint32_t c = index(row + 1, col);
      std::uint32_t d = index(row + 1, col + 1);
      mesh.indices.insert(mesh.indices.end(), { a, c, b, b, c, d });
    }
  }

  float effectiveSkirtDepth = skirtDepthMeters;
  if (effectiveSkirtDepth < 0.0f) {
    effectiveSkirtDepth = autoSkirtDepthMeters(area, n);
  }

  if (effectiveSkirtDepth > 0.0f) {
    std::vector<std::uint32_t> edge;
    edge.reserve(n + 1);

    // Top edge: left -> right.
    edge.clear();
    for (int col = 0; col <= n; ++col) edge.push_back(index(0, col));
    appendSkirtEdge(mesh, edge, effectiveSkirtDepth);

    // Right edge: top -> bottom.
    edge.clear();
    for (int row = 0; row <= n; ++row) edge.push_back(index(row, n));
    appendSkirtEdge(mesh, edge, effectiveSkirtDepth);

    // Bottom edge: right -> left.
    edge.clear();
    for (int col = n; col >= 0; --col) edge.push_back(index(n, col));
    appendSkirtEdge(mesh, edge, effectiveSkirtDepth);

    // Left edge: bottom -> top.
    edge.clear();
    for (int row = n; row >= 0; --row) edge.push_back(index(row, 0));
    appendSkirtEdge(mesh, edge, effectiveSkirtDepth);
  }

  return mesh;
}

} // namespace gv
