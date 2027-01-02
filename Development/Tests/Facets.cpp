#include "Relic/Inlay/Attune/Attune.hpp"
#include <iostream>
using namespace Relic;
using namespace Core;
int main() try{
 Key a{},b{},arc{};a[0]=11;b[0]=22;arc[0]=1;arc[1]=':';arc[3]=0xfc;arc[29]=0xff;
 auto require=[](bool ok){if(!ok)throw std::runtime_error("Facet checks failed");};
 int n=0,bad=0;
 for(int k=1;k<=3;k++)for(int len=1;len<=16;len++)for(int colon=-1;colon<len;colon++){
   std::string name(len,'n');if(colon>=0)name[colon]=':';
   auto ref=FacetReference(arc,name,static_cast<SharedKind>(k)).value();
   std::string msg(1,static_cast<char>(FacetMarker));msg.append(ref.Wire.begin(),ref.Wire.end());
   auto stdq=Quark::Prepare(a,a,b,1,a,msg);
   auto gl=Quark::PrepareInvite(a,a,b,1,a,0,1,msg);
   auto check=[&](const TailData& x,int offset){
     require(!ExtractInlineText(x)&&DecodeEvidenceReference(FacetPayload(x)).value().Wire==ref.Wire);
     TailData expected{};if(offset)expected[0]=GluonMarker;
     std::copy(msg.begin(),msg.end(),expected.begin()+offset);
     if(colon>=0)expected.back()=len;
     require(x==expected);++n;
     auto reject=[&](TailData y){
       try{(void)ExtractInlineText(y);}catch(const Fault&){++bad;return;}
       throw std::runtime_error("accepted malformed Facet");
     };
     auto y=x;y[offset+1]='8';reject(y);
     y=x;y[offset+2]=0;reject(y);
     y=x;y.back()=17;reject(y);
     y=x;std::fill_n(y.begin()+offset+len+4,32,0);reject(y);
     if(offset+msg.size()<53){y=x;y[offset+msg.size()]=1;reject(y);}
   };
   check(stdq.Tail,0);check(gl.Tail,1);
 }
 std::cout<<n<<" regular and Gluon Facets byte-exact, "<<bad<<" malformed inputs rejected\n";
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
