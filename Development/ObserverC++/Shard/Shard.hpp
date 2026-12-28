#pragma once
// Mowsie title-screen shard, self-contained 3D Braille renderer.
// This is an identity illustration only; no keys or authentication are produced.
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Shard {
using Rgb=std::array<int,3>;
struct Vec3 {double x=0,y=0,z=0;};
struct Triangle {int a=0,b=0,c=0;int band=0;};
struct Mesh {
    std::vector<Vec3> vertices;
    std::vector<Triangle> triangles;
};
struct Cell {int x=0,y=0;std::string glyph;Rgb color{};};
// Given one PUBLIC 32-byte key encoded as 64 hex characters, generate a
// reproducible, gently irregular crystal. The Mowsie recovery root is never used.
Mesh Generate(std::string_view publicKey);
// Render a real 3D depth-buffered mesh to a 2x4 Braille subpixel canvas.
std::vector<Cell> Render(const Mesh& mesh,int columns,int rows,double seconds,
                         Rgb primary,Rgb secondary,bool outlines=true);
}
