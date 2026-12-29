#include "ObserverC++/Shard/Shard.hpp"
#include "Relic/Inlay/Hex/Hex.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <string_view>
#include <vector>

namespace Shard {
namespace {
constexpr double pi=3.14159265358979323846;
struct Random {
    std::uint64_t state;
    explicit Random(std::uint64_t seed):state(seed){}
    std::uint64_t Next(){
        std::uint64_t z=(state+=0x9e3779b97f4a7c15ULL);
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
        z=(z^(z>>27))*0x94d049bb133111ebULL;
        return z^(z>>31);
    }
    double Float(double lo,double hi){
        return lo+(hi-lo)*static_cast<double>(Next()>>11)/9007199254740992.0;
    }
};
std::uint64_t PublicSeed(std::string_view key) {
    std::uint64_t seed=14695981039346656037ULL;
    constexpr std::string_view version="MowsieShardBraille/v1/";
    for(unsigned char c:version){seed^=c;seed*=1099511628211ULL;}
    // Only the public key is used, never secret or local password.
    // Hex is decoded so letter case cannot change the geometry.
    const auto digit=[](char c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        return -1;
    };
    if(key.size()==64){
        bool ok=true;
        for(std::size_t i=0;i<64;i+=2){
            const int a=digit(key[i]),b=digit(key[i+1]);
            if(a<0||b<0){ok=false;break;}
            seed^=static_cast<unsigned char>(a*16+b);
            seed*=1099511628211ULL;
        }
        if(ok)return seed;
    }
    // Non-key display labels affect only the mesh.
    for(unsigned char c:key){seed^=c;seed*=1099511628211ULL;}
    return seed;
}
Vec3 Minus(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 Cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double Dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 Normalize(Vec3 v){const double mag=std::sqrt(Dot(v,v));return mag>1e-12?Vec3{v.x/mag,v.y/mag,v.z/mag}:Vec3{0,0,1};}
Vec3 Rotate(Vec3 v,double yaw,double pitch,double roll){
    double c=std::cos(yaw),s=std::sin(yaw);
    double x=c*v.x+s*v.z,z=-s*v.x+c*v.z;
    c=std::cos(pitch);s=std::sin(pitch);
    const double y=c*v.y-s*z;
    z=s*v.y+c*z;
    c=std::cos(roll);s=std::sin(roll);
    return {c*x-s*y,s*x+c*y,z};
}
Rgb Mix(Rgb a,Rgb b,double t){
    t=std::clamp(t,0.,1.);
    Rgb out{};
    for(int i=0;i<3;++i){out[static_cast<std::size_t>(i)]=static_cast<int>(std::lround(
        a[static_cast<std::size_t>(i)]*(1-t)+b[static_cast<std::size_t>(i)]*t));}
    return out;
}
Rgb Lit(Rgb base,double diffuse,double specular){
    Rgb out{};
    const double strength=.31+.83*diffuse;
    for(int i=0;i<3;++i){
        const double value=base[static_cast<std::size_t>(i)]*strength+
            specular*(i==2?165.:i==1?146.:155.);
        out[static_cast<std::size_t>(i)]=static_cast<int>(std::lround(std::clamp(value,0.,255.)));
    }
    return out;
}
struct Projected {double x=0,y=0,z=0;};
double Edge(Projected a,Projected b,double x,double y){
    return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);
}
std::string Glyph(unsigned bits){
    const unsigned cp=0x2800+bits;
    return {static_cast<char>(0xe0|(cp>>12)),
            static_cast<char>(0x80|((cp>>6)&63)),
            static_cast<char>(0x80|(cp&63))};
}
}

Mesh Generate(std::string_view key){
    Random rng(PublicSeed(key));
    // Opposite poles and two staggered pentagons. Only the geometry varies
    // with the public identity; the 20 triangular faces always stay connected.
    constexpr int sides=5;
    const double h=1./std::sqrt(5.);
    const double phase=rng.Float(0,2*pi/sides);
    const double stretch=rng.Float(.975,1.035);
    const double skew=rng.Float(-.085,.085);
    Mesh mesh;
    mesh.vertices.reserve(12);
    mesh.triangles.reserve(20);
    mesh.vertices.push_back({skew,stretch,rng.Float(-.075,.075)});
    for(int ring=0;ring<2;++ring){
        for(int j=0;j<sides;++j){
            const double angle=phase+(2*j+ring)*pi/sides+rng.Float(-.06,.06);
            const double radius=2*h*rng.Float(.935,1.065);
            const double y=(ring==0?h:-h)+rng.Float(-.055,.055);
            mesh.vertices.push_back({radius*std::cos(angle)+skew*y,
                                     y*stretch,radius*std::sin(angle)});
        }
    }
    mesh.vertices.push_back({-skew,-stretch,rng.Float(-.075,.075)});
    for(int j=0;j<sides;++j){
        const int u=1+j, next=1+(j+1)%sides;
        const int l=u+sides, lower=next+sides;
        mesh.triangles.push_back({0,next,u,j%4});
        mesh.triangles.push_back({u,next,l,(j+2)%6});
        mesh.triangles.push_back({next,lower,l,(j+3)%6});
        mesh.triangles.push_back({11,l,lower,(j+4)%6});
    }
    return mesh;
}

std::vector<Cell> Render(const Mesh& mesh,int columns,int rows,double seconds,
                         Rgb primary,Rgb secondary){
    std::vector<Cell> cells;
    if(columns<8||rows<5||mesh.vertices.empty())return cells;
    const int width=columns*2,height=rows*4;
    const std::size_t pixelsCount=static_cast<std::size_t>(width*height);
    std::vector<double> depth(pixelsCount,-1e9);
    std::vector<Rgb> color(pixelsCount);
    std::vector<unsigned char> visible(pixelsCount,0);
    constexpr double cycle=Relic::Hex::FluxSeconds<4>;
    const double phase=2*pi*std::fmod(seconds,cycle)/cycle;
    const double yaw=phase+.32;
    const double pitch=.48+.12*std::sin(phase);
    const double roll=.15+.085*std::sin(phase);
    const double bob=.045*std::sin(phase);
    double minX=1e9,maxX=-1e9,minY=1e9,maxY=-1e9,minZ=1e9,maxZ=-1e9;
    for(Vec3 v:mesh.vertices){
        minX=std::min(minX,v.x);maxX=std::max(maxX,v.x);
        minY=std::min(minY,v.y);maxY=std::max(maxY,v.y);
        minZ=std::min(minZ,v.z);maxZ=std::max(maxZ,v.z);
    }
    const Vec3 center{(minX+maxX)*.5,(minY+maxY)*.5,(minZ+maxZ)*.5};
    // One scale for the entire spin, bounded on both Braille axes.
    double radius=.1;
    for(auto v:mesh.vertices){
        const auto p=Minus(v,center);
        radius=std::max(radius,std::sqrt(Dot(p,p)));
    }
    const double scale=.45*std::min(width,height)/radius;
    std::vector<Vec3> rotated;
    std::vector<Projected> projected;
    rotated.reserve(mesh.vertices.size());projected.reserve(mesh.vertices.size());
    for(Vec3 v:mesh.vertices){
        v=Rotate(Minus(v,center),yaw,pitch,roll);
        rotated.push_back(v);
        const double perspective=6.0/(6.0-v.z);
        projected.push_back({width*.5+v.x*scale*perspective,
                             height*.5+.5-(v.y+bob)*scale*perspective,v.z});
    }
    const Vec3 light=Normalize({-.58,.68,1.3});
    const Vec3 halfway=Normalize({light.x,light.y,light.z+1.});
    const std::array<Rgb,6> palette{{
        Mix(primary,secondary,.08),Mix(primary,secondary,.27),
        Mix(primary,secondary,.51),Mix(primary,secondary,.74),
        Mix(secondary,primary,.08),Mix(primary,secondary,.36)}};
    for(const auto& face:mesh.triangles){
        const auto a=static_cast<std::size_t>(face.a),b=static_cast<std::size_t>(face.b),
                   c=static_cast<std::size_t>(face.c);
        const Vec3 v0=rotated[a],v1=rotated[b],v2=rotated[c];
        Vec3 normal=Normalize(Cross(Minus(v1,v0),Minus(v2,v0)));
        const Vec3 centerFace{(v0.x+v1.x+v2.x)/3.,(v0.y+v1.y+v2.y)/3.,
                              (v0.z+v1.z+v2.z)/3.};
        if(Dot(normal,centerFace)<0)normal={-normal.x,-normal.y,-normal.z};
        const double diffuse=std::max(0.,Dot(normal,light));
        const double spec=std::pow(std::max(0.,Dot(normal,halfway)),25)*.30;
        const Rgb shade=Lit(palette[static_cast<std::size_t>(face.band%6)],diffuse,spec);
        const Projected pa=projected[a],pb=projected[b],pc=projected[c];
        const double area=Edge(pa,pb,pc.x,pc.y);
        if(std::abs(area)<1e-7)continue;
        const int minpx=std::max(0,static_cast<int>(std::floor(std::min({pa.x,pb.x,pc.x}))));
        const int maxpx=std::min(width-1,static_cast<int>(std::ceil(std::max({pa.x,pb.x,pc.x}))));
        const int minpy=std::max(0,static_cast<int>(std::floor(std::min({pa.y,pb.y,pc.y}))));
        const int maxpy=std::min(height-1,static_cast<int>(std::ceil(std::max({pa.y,pb.y,pc.y}))));
        for(int y=minpy;y<=maxpy;++y){
            for(int x=minpx;x<=maxpx;++x){
                const double aa=Edge(pb,pc,x+.5,y+.5)/area;
                const double bb=Edge(pc,pa,x+.5,y+.5)/area;
                const double cc=1-aa-bb;
                if(std::min({aa,bb,cc})<-1e-6)continue;
                const double z=aa*pa.z+bb*pb.z+cc*pc.z;
                const std::size_t idx=static_cast<std::size_t>(y*width+x);
                if(z>depth[idx]){
                    depth[idx]=z;visible[idx]=1;color[idx]=shade;
                }
            }
        }
    }
    static constexpr std::array<std::array<unsigned,2>,4> dots{{
        {{0x01,0x08}},{{0x02,0x10}},{{0x04,0x20}},{{0x40,0x80}}}};
    for(int y=0;y<rows;++y){
        for(int x=0;x<columns;++x){
            unsigned bits=0;
            std::array<int,3> sums{};
            int count=0;
            for(int py=0;py<4;++py){
                for(int px=0;px<2;++px){
                    const std::size_t idx=static_cast<std::size_t>((y*4+py)*width+x*2+px);
                    if(!visible[idx])continue;
                    bits|=dots[static_cast<std::size_t>(py)][static_cast<std::size_t>(px)];
                    for(int k=0;k<3;++k)sums[static_cast<std::size_t>(k)]+=color[idx][static_cast<std::size_t>(k)];
                    ++count;
                }
            }
            if(!bits)continue;
            cells.push_back({x,y,Glyph(bits),
                 {sums[0]/count,sums[1]/count,sums[2]/count}});
        }
    }
    return cells;
}
}
