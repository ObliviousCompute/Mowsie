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
    if(Udp){
        Udp->Announce();
        NextHeartbeat=Prism::Clock::now()+Prism::Reachability;
        Udp->Request(Interests());
        ReannounceInvitations();
    }
}
bool Attune::Recite() const {
    if(!Portable() && DexFile.empty())return true;
    std::ostringstream out;
    if(Portable()){
        out<<(Custody.Indexed?"[Glyph]\n":"[Stasis]\n")<<Core::Hex(GlyphID)<<"\n[Compute]\n"<<ComputeRows;
        if(!ComputeRows.empty() && ComputeRows.back()!='\n')out<<'\n';
    }
    out<<"[Photons]\n"<<PhotonRows;
    if(!GlassAccent.empty() || GlassFlux!=2){
        out<<"[Glass]\n";
        if(!GlassAccent.empty())out<<"Accent:"<<GlassAccent<<'\n';
        if(GlassFlux!=2)out<<"Flux:"<<GlassFlux<<'\n';
    }
    out<<"[Scribes]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        if(Custody.OwnsKey(arc)||Geometry.Classification(arc)==FacetKind::Field)continue;
        const auto write=[&](const Origin& origin){
            out<<"Scribe:"<<f.Text<<':'<<Core::Hex(arc)<<':'<<origin.Text()<<'\n';
        };
        // Last recorded route is the dormant fallback on re-open.
        for(const auto& origin:f.Remembered)if(f.LastRoute!=origin)write(origin);
        if(f.LastRoute && f.Remembered.contains(*f.LastRoute))write(*f.LastRoute);
    }
    for(const auto& endpoint:Geometry.Bootstrap)
        out<<"Bootstrap:"<<endpoint.Text()<<'\n';
    out<<"[Etched]\n";
    const auto now=Prism::Clock::now();
    const auto wall=std::chrono::system_clock::now();
    for(const auto& [arc,f]:Geometry.Facets){
        if(f.Flag!=Mode::Transient || f.EtchedUntil<=now || Geometry.HasWorm(arc) || Geometry.HasField(arc) || f.Kind==FacetKind::Scribe)continue;
        const auto kind=f.Kind==FacetKind::Worm?SharedKind::Worm:f.Kind==FacetKind::Field?SharedKind::Field:SharedKind::Mowsie;
        if(const auto object=FacetReference(arc,f.Text,kind)){
            const auto expiry=std::chrono::duration_cast<std::chrono::milliseconds>(wall.time_since_epoch()+(f.EtchedUntil-now));
            out<<expiry.count()<<' '<<EncodeShared(*object)<<'\n';
        }
    }
    out<<"[Roster]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        const auto kind=Geometry.Classification(arc);
        if(Geometry.HasWorm(arc) || (kind==FacetKind::Worm && f.Flag==Mode::Transient) ||
           (f.EtchedUntil!=Prism::Time::min() && kind!=FacetKind::Scribe && !Geometry.HasField(arc)) ||
           (!f.Remembered.empty()&&kind!=FacetKind::Field) || (f.Flag==Mode::Transient && !Portable()))continue;
        if(const auto object=FacetReference(arc,f.Text,kind==FacetKind::Worm?SharedKind::Worm:kind==FacetKind::Field?SharedKind::Field:SharedKind::Mowsie))
            out<<EncodeShared(*object)<<'\n';
    }
    out<<"[Interests]\n";
    for(const auto& [arc,f]:Geometry.Facets){
        const bool worm=Geometry.HasWorm(arc);
        if(f.EtchedUntil!=Prism::Time::min() && !worm && f.Kind!=FacetKind::Scribe && !Geometry.HasField(arc))continue;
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
    out<<"[Shell]\nSlots:"<<Geometry.ShellLimit<<'\n';
    for(const auto& seat:Geometry.Shell())
        out<<(seat.Reserved?"Reserved:":"Transient:")<<Core::Hex(seat.Arc)<<'\n';
    for(const auto& arc:Geometry.Scribes())if(Geometry.ShellBlocked(arc))out<<"Excluded:"<<Core::Hex(arc)<<'\n';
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
bool Attune::ValidAccent(std::string_view value){
    if(value.size()!=7 || value.front()!='#')return false;
    unsigned rgb=0;
    const auto end=value.data()+value.size();
    const auto result=std::from_chars(value.data()+1,end,rgb,16);
    return result.ec==std::errc{} && result.ptr==end;
}
std::map<Core::Key,Attune::StockScribe> Attune::StockScribes() const {
    std::map<Core::Key,StockScribe> out;
    for(const auto& key:Geometry.Scribes()){
        const auto& f=Geometry.Facets.at(key);
        if(f.Flag==Mode::Retained && !f.Remembered.empty())
            out.emplace(key,StockScribe{f.Text,f.Remembered,Geometry.Reserved(key)});
    }
    return out;
}
bool Attune::PinStockScribe(const Core::Key& arc,const StockScribe& scribe){
    // Opt-in only. Never overwrite an existing label, block, or unpin.
    if(Geometry.Contains(arc) || Custody.OwnsKey(arc) || scribe.Routes.empty() ||
       Geometry.FacetCount()>=Prism::FacetLimit ||
       (scribe.Reserved && Geometry.PinnedShards().size()>=Geometry.ShellCapacity()))return false;
    Geometry.SetName(arc,scribe.Name);
    auto& f=Geometry.Facets.at(arc);
    f.Kind=FacetKind::Scribe;
    f.Remembered=scribe.Routes;
    f.ShellMode=scribe.Reserved?Mode::Retained:Mode::Transient;
    Geometry.SetInterest(arc,Mode::Retained);
    if(Recite()){
        Geometry.RefreshShell(Prism::Clock::now());
        NextHeartbeat=Time::min();
        return true;
    }
    Geometry.Facets.erase(arc);
    return false;
}
void Attune::ParseProfile(std::string_view profile){
    std::istringstream in{std::string(profile)};
    std::string line,section;
    bool hasShell=false;
    std::set<Core::Key> reservations,exclusions;
    std::vector<Core::Key> transients;
    while(std::getline(in,line)){
        if(line.empty()||line[0]=='#')continue;
        if(line[0]=='['){section=line;if(section=="[Shell]")hasShell=true;continue;}
        if(section=="[Shell]"){
            if(line.starts_with("Slots:")){
                std::size_t n=0;
                const auto end=line.data()+line.size();
                const auto parsed=std::from_chars(line.data()+6,end,n);
                if(parsed.ec==std::errc{} && parsed.ptr==end && n>=1 && n<=Prism::MaxShell)Geometry.ShellLimit=n;
            }else if(line.starts_with("Transient:")){
                const auto bytes=FromHex(line.substr(10));
                if(bytes && bytes->size()==32 && transients.size()<Prism::MaxShell){
                    const auto key=Prism::Prefix(*bytes);
                    if(std::ranges::find(transients,key)==transients.end())transients.push_back(key);
                }
            }else if(line.starts_with("Reserved:") || line.starts_with("Excluded:")){
                const auto bytes=FromHex(line.substr(9));
                auto& keys=line.starts_with("Excluded:")?exclusions:reservations;
                if(bytes && bytes->size()==32)keys.insert(Prism::Prefix(*bytes));
            }
            continue;
        }
        if(Portable() && (section=="[Stasis]" || section=="[Glyph]")){
            const auto id=FromHex(line);
            if(!id || id->size()!=GlyphID.size() || GlyphID!=Core::Key{})
                throw std::runtime_error("Invalid Invoke pairing identifier");
            GlyphID=Prism::Prefix(*id);continue;
        }
        if(Portable() && section=="[Compute]"){ComputeRows+=line+'\n';continue;}
        if(section=="[Photons]"){PhotonRows+=line+'\n';continue;}
        if(section=="[Glass]"){
            if(line.starts_with("Accent:") && ValidAccent(std::string_view(line).substr(7)))
                GlassAccent=line.substr(7);
            else if(line.size()==6 && line.starts_with("Flux:") && line[5]>='0' && line[5]<='3')
                GlassFlux=static_cast<unsigned>(line[5]-'0');
            continue;
        }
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
            f.Kind=FacetKind::Scribe;f.Remembered.insert(*origin);f.LastRoute=*origin;
            Geometry.SetInterest(item->Address,Mode::Retained);
        }else if(section=="[Etched]"){
            const auto pos=line.find(' ');
            if(pos==line.npos)continue;
            std::int64_t expiry=0;
            const auto parsed=std::from_chars(line.data(),line.data()+pos,expiry);
            if(parsed.ec!=std::errc{} || parsed.ptr!=line.data()+pos)continue;
            using namespace std::chrono;
            const auto now=duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
            if(expiry<=now)continue;
            const auto item=DecodeShared(line.substr(pos+1));
            if(!item || Custody.OwnsKey(item->Address) || Geometry.HasWorm(item->Address) ||
               Geometry.Pinned(item->Address) || !Compatible(item->Kind,Geometry.Classification(item->Address)))continue;
            Geometry.SetName(item->Address,item->Name);
            auto& f=Geometry.Facets.at(item->Address);
            f.Kind=SharedType(item->Kind);
            f.Line=f.EtchedUntil=Prism::Clock::now()+milliseconds(std::min(expiry-now,duration_cast<milliseconds>(Prism::FacetLifetime).count()));
        }else if(section=="[Roster]"){
            const auto item=DecodeShared(line);if(!item)continue;
            Geometry.SetName(item->Address,item->Name);
            if(Custody.OwnsKey(item->Address))Custody.RenameIdentity(item->Address,item->Name);
            auto& f=Geometry.Facets.at(item->Address);
            if(f.Kind!=FacetKind::Scribe)f.Kind=SharedType(item->Kind);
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
            if(kind==FacetKind::Worm && !Geometry.HasWorm(arc) && !Geometry.Contains(arc) && mode!=Mode::Blocked)continue;
            Geometry.SetInterest(arc,mode);
            if(Geometry.Contains(arc)){
                Geometry.Facets.at(arc).Kind=kind;
                if(slots<Focus::AssembliesPerField)WireFocus.SetSlots(arc,slots);
            }
        }
    }
    // Older profiles and the shared stock template used one pin for both.
    // Apply only after [Interests] has restored unpins and blocks.
    std::size_t count=0;
    for(const auto& key:Geometry.Scribes()){
        auto& f=Geometry.Facets.at(key);
        const bool reserve=Geometry.Selected(key) && !Custody.OwnsKey(key) &&
            (!hasShell || reservations.contains(key));
        f.ShellMode=exclusions.contains(key)?Mode::Blocked:reserve?Mode::Retained:Mode::Transient;
        if(f.ShellMode==Mode::Retained)++count;
    }
    // Never silently evict older reservations when upgrading a large roster.
    Geometry.ShellLimit=std::max(count,Geometry.ShellLimit);
    Geometry.TransientSeats=std::move(transients);
    Geometry.RefreshShell(Prism::Clock::now());
}
// Desktop supplies the public file; Android supplies its exact packaged bytes.
// OpenInvoke already parsed any existing private preferences. Never replay
// defaults on top of them, including when a later build adds another route.
void Attune::ConjurePortable(std::string_view seed){
    if(!Portable() || !Custody.Restoring)throw std::logic_error("Invoke not awaiting restoration");
    if(Custody.Preferences().empty() && !seed.empty())ParseProfile(seed);
    const auto fields=RestoreGlyph();
    Custody.Restoring=false;
    FinishRestoration(fields);
}
void Attune::Conjure(const std::filesystem::path& seed){
    if(Portable()){
        if(Custody.Preferences().empty() && !seed.empty()){
            std::ifstream in(seed);
            ConjurePortable(std::string(std::istreambuf_iterator<char>(in),{}));
        }else ConjurePortable({});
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
