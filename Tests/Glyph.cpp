#include "Relic/Inlay/Attune/Attune.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <unistd.h>
#include <sys/stat.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
static_assert(Attune::GlyphWindow==Hex::Flux<3> && Hex::Flux<3> == std::chrono::microseconds(65536000));
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
template<class F>void reject(F f,const char* reason){try{f();}catch(const std::exception&){return;}throw std::runtime_error(reason);}
struct Tmp{
    fs::path dir;
    Tmp(){auto name=(fs::temp_directory_path()/"glyph-XXXXXX").string();check(::mkdtemp(name.data()),"temp");dir=name;}
    ~Tmp(){std::error_code ignored;fs::remove_all(dir,ignored);}
};
std::string readFile(const fs::path& path){
    std::ifstream in(path,std::ios::binary);check(bool(in),"missing file");
    return {std::istreambuf_iterator<char>(in),{}};
}
void load(Attune& a,const fs::path& file,const Crumb::Entropy& e){
    a.Custody.LoadCrumb(e);a.OpenInvoke(file);a.Conjure();
}
void say(Attune& a,Core::Key worm,std::string_view text){
    WormMessage m;const auto owner=*a.Custody.PublicArc();
    std::copy_n(owner.begin(),8,m.SenderPrefix.begin());
    m.Payload.assign(text.begin(),text.end());
    a.Geometry.Commit(worm,a.Geometry.Prepare(worm,m));
}
}
int main()try{
    Tmp t;const auto seed=Crumb::Random();
    const auto inv=t.dir/"First.invoke",glyph=t.dir/"First.glyph";const auto peer=Core::RandomKey();
    reject([&]{Crumb::Create(inv,seed,"");},"blank password");
    Crumb::Create(inv,seed,"temp");
    Core::Key source{},worm{},field{};std::string first,second;
    Attune other;other.Custody.LoadCrumb(Crumb::Random());
    {
        Attune a;load(a,inv,seed);
        source=*a.Custody.PublicArc();
        check(a.SetFacetInterest(peer,Mode::Retained,"Label"),"first pin");
        const auto pin=readFile(inv);check(a.SetFacetInterest(peer,Mode::Blocked,"Label"),"block");
        check(readFile(inv).starts_with(pin) && readFile(inv).size()>pin.size(),"Invoke change was not incremental");
        const auto start=Prism::Clock::now();
        for(unsigned i=0;i<28;++i){
            field=a.Geometry.PrimeField(Core::Field::Amber("Room"+std::to_string(i),"Gold",5000+i,source));
            a.RememberField(field);a.SaveSingularity(field);
        }
        const auto recipient=*other.Custody.PublicArc();
        auto invite=a.Custody.CreateWorm("First",recipient,"Unpublished");
        worm=a.Geometry.CommitCreated(std::move(invite),recipient,"Two");a.SaveGeometry();
        const auto after=Prism::Clock::now();a.Service(start+Hex::Flux<3>-std::chrono::nanoseconds(1),{});
        check(!fs::exists(glyph),"early Glyph write");
        say(a,worm,"one");say(a,worm,"two");a.Service(after+Hex::Flux<3>,{});
        first=readFile(glyph);
        const auto saved=readFile(inv);
        const auto im=fs::last_write_time(inv),gm=fs::last_write_time(glyph);
        a.Service(after+Hex::Flux<2>,{});a.Checkpoint();a.Flush();
        check(im==fs::last_write_time(inv)&&gm==fs::last_write_time(glyph),"idle profile rewrote data");
        say(a,worm,"a private message");check(readFile(glyph)==first,"message forced a synchronous write");
        a.Checkpoint();
        second=readFile(glyph);
        check(second.starts_with(first) && second.size()>first.size(),"Glyph append");
        check(second.size()-first.size()<2048,"unchanged Fields copied on a single Worm edit");
        check(saved==readFile(inv),"message rewrote Invoke");
        std::cout<<"Initial Glyph "<<first.size()<<" bytes; one message added "<<second.size()-first.size()<<" bytes across 28 retained Fields\n";
        for(const auto& name:{inv,glyph}){
            struct stat info{};check(::stat(name.c_str(),&info)==0 && !(info.st_mode&0077),"permissions");
            const auto raw=readFile(name);
            for(const auto* word:{"Unpublished","a private message","Room27","[Roster]","Label"})
                check(raw.find(word)==raw.npos,"cleartext escaped");
        }
    }
    Crumb::ChangeSecret(inv,"temp","updated");
    reject([&]{Crumb::Unlock(inv,"temp");},"old secret");
    check(Crumb::Unlock(inv,"updated")==seed,"password reset");
    {
        Attune a;load(a,inv,seed);
        check(a.Geometry.Blocked(peer) && a.Geometry.HasField(field),"restore preferences");
        check(a.Geometry.FindWorm(worm) && a.Geometry.Tails().size()==3,"restore Worm");
        check(a.Geometry.Balance(field,source)==5027,"Field balance");
    }
    for(const auto end:{first.size()+1,first.size()+96,second.size()-1}){
        fs::resize_file(glyph,0);std::ofstream(glyph,std::ios::binary).write(second.data(),static_cast<std::streamsize>(end));
        Attune a;load(a,inv,seed);check(a.Geometry.Tails().size()==2,"incomplete write escaped");
        say(a,worm,"retry");a.Flush();
        Attune b;load(b,inv,seed);check(b.Geometry.Tails().size()==3,"retry after interruption");
    }
    {
        auto bad=second;bad.back()^=1;std::ofstream(glyph,std::ios::binary)<<bad;
        reject([&]{Attune a;load(a,inv,seed);},"corrupt authenticated batch");
        check(readFile(glyph)==bad,"corrupt file overwritten");
    }
    fs::remove(glyph);fs::create_symlink(inv,glyph);
    reject([&]{CheckInvokePath(inv,false);},"symlink companion");
    fs::remove(glyph);
    {
        Attune a;load(a,inv,seed);
        check(a.Geometry.HasWorm(worm) && !a.Geometry.FindWorm(worm) && !a.Geometry.HasField(field),"Invoke-only");
        check(a.Geometry.Tails().empty() && a.Geometry.Blocked(peer),"Invoke-only preferences");
        for(unsigned i=0;i<405;++i)check(a.SetFacetInterest(peer,Mode::Retained,"Alias"+std::to_string(i)),"profile compaction");
        Attune b;load(b,inv,seed);
        check(*b.Geometry.NameFor(peer)=="Alias404","compaction lost changes");
    }
    const auto legacy=t.dir/"Old.inv",companion=t.dir/"Old.stasis",next=t.dir/"Next.invoke";
    Crumb::Create(legacy,seed,"old");
    {
        Attune a;load(a,legacy,seed);a.SetFacetInterest(peer,Mode::Blocked,"Old");
        field=a.Geometry.PrimeField(Core::Field::Amber("Legacy","Gold",234,source));a.RememberField(field);a.SaveSingularity(field);
        a.Submit({field,source,*other.Custody.PublicArc(),1,"",true});a.Flush();
    }
    const auto original=readFile(legacy),history=readFile(companion);
    {
        Attune a;a.Custody.LoadCrumb(seed);a.Migrate(legacy,next,"old");
        Attune b;load(b,next,seed);
        check(b.Geometry.Balance(field,source)==233 && b.Geometry.Blocked(peer),"legacy migration");
        check(b.Custody.Last(field,source) && b.Custody.Last(field,source)->Matches(b.Geometry.Personal(field,source).Latest()),"migration missed guard");
        reject([&]{CheckInvokePath(next,true);},"destination overwrite");
    }
    check(original==readFile(legacy)&&history==readFile(companion),"migration wrote original");
    fs::copy_file(t.dir/"Next.glyph",glyph);
    reject([&]{Attune a;load(a,inv,seed);},"companion lineage mismatch");
    std::cout<<"Flux 3, incremental writes, privacy, partial frames, integrity, migration and compaction passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
