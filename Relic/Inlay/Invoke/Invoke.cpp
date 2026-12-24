#include "Relic/Inlay/Invoke/Invoke.hpp"
#include <algorithm>
#include <charconv>
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <set>
#include <system_error>
#include <utility>
#include <stdexcept>
#include <vector>
#include "Relic/Inlay/Attune/Attune.hpp"

namespace Relic {
std::filesystem::path ProfileHome(){
    if(const char* xdg=std::getenv("XDG_CONFIG_HOME");xdg&&*xdg)return std::filesystem::path(xdg)/"Observer";
    if(const char* home=std::getenv("HOME");home&&*home)return std::filesystem::path(home)/".config"/"Observer";
    return {};
}


void Attune::Bootstrap(const std::filesystem::path& seed){
    if(!Portable() && DexFile.empty() && !seed.empty()){
        // Keep the seed-file priority (host spelling, then numeric port).
        // Live topology and subsequent sends use only binary Origins.
        std::map<std::pair<std::string,std::uint16_t>,Origin> routes;
        std::ifstream in(seed);
        for (std::string line;std::getline(in,line);) {
            if (!line.starts_with("Bootstrap:")) continue;
            const auto split=line.rfind(':');
            if (split<=10) continue;
            std::uint16_t port=0;
            const auto end=line.data()+line.size();
            const auto parsed=std::from_chars(line.data()+split+1,end,port);
            if (parsed.ec!=std::errc{} || parsed.ptr!=end) continue;
            const auto host=line.substr(10,split-10);
            if (auto origin=Origin::Pack({host,port});origin && origin->Specified())
                routes.emplace(std::pair{host,port},*origin);
        }
        Geometry.Bootstrap.clear();
        for (const auto& [key,origin]:routes) Geometry.Bootstrap.push_back(origin);
    }
    if(Udp){Udp->Announce();NextHeartbeat=Prism::Clock::now()+Prism::Reachability;Udp->Request(Interests());}
}
bool Attune::Recite() const {
    if(!Portable() && DexFile.empty())return true;
    std::ostringstream out;
    if(Portable()){
        out<<(Custody.Indexed?"[Glyph]\n":"[Stasis]\n")<<Core::Hex(GlyphID)<<"\n[Compute]\n"<<ComputeRows;
        if(!ComputeRows.empty() && ComputeRows.back()!='\n')out<<'\n';
    }
    out<<"[Photons]\n"<<PhotonRows<<"[Scribes]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        if(Custody.OwnsKey(arc)||Geometry.Classification(arc)==FacetKind::Field)continue;
        for(const auto& origin:f.Remembered)
            out<<"Scribe:"<<f.Text<<':'<<Core::Hex(arc)<<':'<<origin.Text()<<'\n';
    }
    for(const auto& endpoint:Geometry.Bootstrap)
        out<<"Bootstrap:"<<endpoint.Text()<<'\n';
    out<<"[Roster]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        const auto kind=Geometry.Classification(arc);
        if(kind==FacetKind::Worm || (!f.Remembered.empty()&&kind!=FacetKind::Field) || (f.Flag==Mode::Transient && !Portable()))continue;
        if(const auto object=FacetReference(arc,f.Text,kind==FacetKind::Field?SharedKind::Field:SharedKind::Mowsie))
            out<<EncodeShared(*object)<<'\n';
    }
    out<<"[Interests]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        const bool worm=Geometry.HasWorm(arc);
        // A Scale restores private access, not the user's Merit choice.
        // Worms have no [Roster] row to carry an implicit pin in legacy profiles.
        if(!worm && f.Flag==Mode::Transient && f.Remembered.empty() &&
           (!Portable() || f.Text.empty() || Geometry.Classification(arc)==FacetKind::Worm))continue;
        const char* state=f.Flag==Mode::Blocked?"Blocked":f.Flag==Mode::Retained?"Pinned":"Transient";
        const auto kind=(Portable()||worm)?Geometry.Classification(arc):f.Kind;
        const char* type=kind==FacetKind::Field?"Field":kind==FacetKind::Scribe?"Scribe":
                         kind==FacetKind::Worm?"Worm":"Mowsie";
        if(!Portable() && !worm && f.Flag==Mode::Retained&&WireFocus.Slots(arc)==Focus::AssembliesPerField&&
           (f.Remembered.empty()||f.Kind==FacetKind::Scribe))continue;
        out<<state<<' '<<type<<' '<<Core::Hex(arc)<<' '<<WireFocus.Slots(arc)<<'\n';
    }
    try{Custody.CommitProfile(out.str());return true;}
    catch(const std::exception& e){std::cerr<<"Invoke: "<<e.what()<<'\n';return false;}
}
bool Attune::KillWorm(const Core::Key& arc){
    if(!Geometry.KillWorm(arc))return false;
    WormHeartbeats.erase(arc);
    if(!SaveGeometry())throw std::runtime_error("Could not persist Worm removal");
    return true;
}
bool Attune::SaveGeometry() const {
    if(Portable())return Recite();
    return DexFile.empty() || (Recite() && Geometry.SaveMemory(DexFile.parent_path()/"Prism"));
}
void Attune::ParseProfile(std::string_view profile){
    std::istringstream in{std::string(profile)};
    std::string line,section;
    while(std::getline(in,line)){
        if(line.empty()||line[0]=='#')continue;
        if(line[0]=='['){section=line;continue;}
        if(Portable() && (section=="[Stasis]" || section=="[Glyph]")){
            const auto id=FromHex(line);
            if(!id || id->size()!=GlyphID.size() || GlyphID!=Core::Key{})
                throw std::runtime_error("Invalid Invoke pairing identifier");
            GlyphID=Prism::Prefix(*id);continue;
        }
        if(Portable() && section=="[Compute]"){ComputeRows+=line+'\n';continue;}
        if(section=="[Photons]"){PhotonRows+=line+'\n';continue;}
        if(section=="[Scribes]"&&(line.starts_with("Scribe:")||line.starts_with("Bootstrap:"))){
            const auto port=line.rfind(':'),host=line.rfind(':',port-1);
            if(host==std::string::npos||host<=7||host+1>=port)continue;
            std::uint16_t number=0;
            const auto end=line.data()+line.size();
            const auto parsed=std::from_chars(line.data()+port+1,end,number);
            if(parsed.ec!=std::errc{}||parsed.ptr!=end||!number)continue;
            const auto origin=Origin::Pack({line.substr(host+1,port-host-1),number});
            if(!origin || !origin->Specified())continue;
            if(line.starts_with("Bootstrap:")){
                Geometry.Bootstrap.push_back(*origin);
                continue;
            }
            auto item=DecodeShared("Mowsie:"+line.substr(7,host-7));
            if(!item||Custody.OwnsKey(item->Address))continue;
            Geometry.SetName(item->Address,item->Name);
            auto& f=Geometry.Facets.at(item->Address);
            f.Kind=FacetKind::Scribe;f.Remembered.insert(*origin);
            Geometry.SetInterest(item->Address,Mode::Retained);
        }else if(section=="[Roster]"){
            const auto item=DecodeShared(line);if(!item)continue;
            Geometry.SetName(item->Address,item->Name);
            if(Custody.OwnsKey(item->Address))Custody.RenameIdentity(item->Address,item->Name);
            auto& f=Geometry.Facets.at(item->Address);
            if(f.Kind!=FacetKind::Scribe)f.Kind=item->Kind==SharedKind::Field?FacetKind::Field:FacetKind::Mowsie;
            Geometry.SetInterest(item->Address,Mode::Retained);
        }else if(section=="[Interests]"){
            std::istringstream row(line);std::string state,type,hex;std::size_t slots;
            if(!(row>>state>>type>>hex>>slots)||slots>Focus::AssembliesPerField)continue;
            if(state!="Pinned"&&state!="Blocked"&&state!="Transient")continue;
            const auto mode=state=="Blocked"?Mode::Blocked:state=="Pinned"?Mode::Retained:Mode::Transient;
            const auto kind=type=="Field"?FacetKind::Field:type=="Scribe"?FacetKind::Scribe:
                            type=="Worm"?FacetKind::Worm:FacetKind::Mowsie;
            const auto bytes=FromHex(hex);if(!bytes||bytes->size()!=32)continue;
            const auto arc=Prism::Prefix(*bytes);
            if(kind==FacetKind::Worm && !Geometry.HasWorm(arc) && mode!=Mode::Blocked)continue;
            Geometry.SetInterest(arc,mode);
            if(Geometry.Contains(arc)){
                Geometry.Facets.at(arc).Kind=kind;
                if(slots<Focus::AssembliesPerField)WireFocus.SetSlots(arc,slots);
            }
        }
    }
}
void Attune::Conjure(const std::filesystem::path& seed){
    if(Portable()){
        if(!Custody.Restoring)throw std::logic_error("Invoke already conjured");
        if(Custody.Preferences().empty() && !seed.empty()){
            std::ifstream in(seed);
            ParseProfile(std::string(std::istreambuf_iterator<char>(in),{}));
        }
        const auto fields=RestoreGlyph();
        Custody.Restoring=false;
        FinishRestoration(fields);
        return;
    }
    if(DexFile.empty()){RefreshHeartbeat(false);Bootstrap(seed);return;}
    const auto home=DexFile.parent_path();
    Custody.Attach(Geometry,home/"Invoke");
    if(Custody.Preferences().empty()){
        std::ifstream in(seed);
        ParseProfile(std::string(std::istreambuf_iterator<char>(in),{}));
    }else ParseProfile(Custody.Preferences());
    Geometry.LoadMemory(home/"Prism");
    ServiceInterests();
    const auto restored=Geometry.RestoreFieldStates(FieldPath);
    FinishRestoration(restored.Fields);
    for(const auto& reason:restored.Rejected)std::cerr<<"Invoke skipped Singularity: "<<reason<<'\n';
}
void Attune::FinishRestoration(const std::vector<Core::Hash>& fields){
    if(const auto arc=Custody.PublicArc()){
        Geometry.SetName(*arc,Custody.Name(*arc));
        if(!Geometry.Blocked(*arc))Geometry.SetInterest(*arc,Mode::Retained);
    }

    for(const auto& arc:fields){
        RememberField(arc,false);
        if(Geometry.ContinuumPending(arc) && !Geometry.Blocked(arc))Geometry.RequestReplacement(arc,false);
    }
    std::set<Core::Key> orphaned;
    for(const auto& tail:Geometry.Tails())if(!Geometry.Contains(tail.Arc))orphaned.insert(tail.Arc);
    for(const auto& arc:orphaned)Geometry.ForgetTails(arc);
    if(!Recite())throw std::runtime_error("cannot recite Invoke");
    RefreshHeartbeat(false);
    Bootstrap();
}
void Attune::RequestField(const Core::Hash& field,bool purge){
    if(!Udp || Geometry.Blocked(field))throw std::runtime_error("Field acquisition requires network and active Facet");
    auto owner=Custody.PublicArc();
    if(purge && owner)Custody.Bind(field,*owner);
    Geometry.RequestReplacement(field,purge,purge?owner:std::nullopt);
    WireFocus.Reopen(field);
    Geometry.Seek(field);
    Udp->Request(std::span<const Core::Key>(&field,1));
}
void Attune::SyncWorm(const Core::Hash& arc){
    if(!Udp || Geometry.Blocked(arc) || !Geometry.HasWorm(arc))throw std::runtime_error("Worm Sync requires active Worm and network");
    if(const auto* head=Geometry.FindWorm(arc))Udp->Publish(*head);else Udp->Publish(Geometry.Snapshot(arc));
    for(const auto& scale:Geometry.Invites(arc,true))Udp->Dispatch(scale.Wire());
}
void Attune::SaveSingularity(const Core::Hash& field){
    if(Geometry.ShouldRetain(field) && !Geometry.Blocked(field) && Geometry.State(field)!=Mode::Retained){
        Geometry.SetInterest(field,Mode::Retained);SaveGeometry();
    }
    if(Portable()){
        Custody.Dirty();
        if(!Recite())throw std::runtime_error("Cannot save Field interest");
        if(!Custody.Indexed)SaveGlyph();
        return;
    }
    if(!FieldPath.empty()){
        if(Geometry.ShouldRetain(field))Geometry.SaveFieldState(FieldPath,field);
        else std::filesystem::remove(FieldPath/(Core::Hex(field)+".singularity"));
    }
}
void Attune::Checkpoint(){
    if(!Custody.Indexed)return;
    if(!Recite())throw std::runtime_error("Cannot checkpoint Invoke");
    if(Custody.ContentsChanged)SaveGlyph();
}
void Attune::Flush(){
    ServiceInterests();
    if(Custody.Indexed){Checkpoint();return;}
    Geometry.Persist();
    if(Portable()){
        if(!Recite())throw std::runtime_error("Cannot save Invoke");
        SaveGlyph();return;
    }
    for(const auto& field:Geometry.FieldArcs())SaveSingularity(field);
    if(!SaveGeometry())throw std::runtime_error("cannot save Prism");
}


}
