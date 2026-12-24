#include "Relic/Inlay/Attune/Attune.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void check(bool v,const char* what){if(!v)throw std::runtime_error(what);}
template<class F> void refuse(F fn,const char* what){
    try{fn();}catch(const std::exception&){return;}
    throw std::runtime_error(what);
}
struct Temp {
    fs::path dir;
    Temp(){auto name=(fs::temp_directory_path()/"secret-XXXXXX").string();check(::mkdtemp(name.data()),"temp");dir=name;}
    ~Temp(){std::error_code ec;fs::remove_all(dir,ec);}
};
std::string bytes(const fs::path& file){
    std::ifstream in(file,std::ios::binary);check(bool(in),"missing profile");
    return {std::istreambuf_iterator<char>(in),{}};
}
}
int main()try{
    Temp t;
    const auto inv=t.dir/"Local.invoke",glyph=t.dir/"Local.glyph";
    const auto seed=Crumb::Random();
    Crumb::Create(inv,seed,Crumb::OptionalSecret(""));
    check(Crumb::Passwordless(inv)&&Crumb::Unlock(inv,"")==seed,"no-secret creation");
    Core::Hash field{};Core::Key me{};
    {
        Attune a;a.Custody.LoadCrumb(seed);a.OpenInvoke(inv);a.Conjure();
        me=*a.Custody.PublicArc();
        field=a.Geometry.PrimeField(Core::Field::Amber("Garden","Seeds",700,me));
        a.RememberField(field);a.SaveSingularity(field);a.Flush();
    }
    const auto saved=bytes(glyph);
    const auto id=Crumb::PublicIdentity(inv);
    check(id==Core::Hex(me)&&Crumb::Passwordless(inv),"mode or identity lost on first commit");
    const auto reopen=[&](std::string_view password){
        Attune a;a.Custody.LoadCrumb(Crumb::Unlock(inv,password));a.OpenInvoke(inv);a.Conjure();
        check(*a.Custody.PublicArc()==me&&a.Geometry.Balance(field,me)==700,"wrong identity or Glyph");
    };
    reopen("");
    Crumb::ChangeSecret(inv,"","sample");
    check(!Crumb::Passwordless(inv),"adding Secret");
    const auto locked=bytes(inv);
    refuse([&]{Crumb::Unlock(inv,"");},"blank opened protected profile");
    refuse([&]{Crumb::ChangeSecret(inv,"wrong","");},"wrong Secret removed protection");
    check(locked==bytes(inv),"failed change overwrote profile");
    reopen("sample");
    Crumb::ChangeSecret(inv,"sample","");
    check(Crumb::Passwordless(inv)&&Crumb::PublicIdentity(inv)==id,"removing Secret");
    reopen("");
    check(bytes(glyph)==saved,"Secret change rewrote Glyph");
    check(::chmod(inv.c_str(),0644)==0,"chmod");
    refuse([&]{Crumb::Unlock(inv,"");},"unsafe permissions accepted");
    std::cout<<"Optional Secret: direct open, opt in, denied removal, opt out and retained data passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
