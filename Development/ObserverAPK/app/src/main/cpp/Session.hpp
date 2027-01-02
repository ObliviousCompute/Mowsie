#pragma once
#include "Relic/Inlay/Attune/Attune.hpp"
#include <openssl/crypto.h>
#include <sys/stat.h>
#include <fstream>
#include <map>

namespace Phone {
using namespace Relic;

// Share is reserved for followable Mowsie and Field references. The phone
// may display a Worm's public Arc as a locator, never its private Scale.
struct Row {
    std::string Kind, Name, Arc, Info, Share;
    std::string ModeName, Currency, Held, Mass;
    std::string Continuum{};
};

inline void Require(bool ok,const char* message) {
    if (!ok) throw std::invalid_argument(message);
}
inline void Name(const std::string& value) {
    Require(Core::ValidPublicName(value),
            "Use 1 to 16 UTF-8 bytes without control characters.");
}
inline Core::Key Key(std::string_view hex) {
    auto bytes=FromHex(hex);
    Require(bytes && bytes->size()==32,"Invalid selection.");
    return Prism::Prefix(*bytes);
}
inline std::string Public(std::string_view text) {
    const auto item=DecodeShared(text);
    return item ? EncodeShared(*item) : std::string{};
}

struct Entropy {
    Crumb::Entropy bytes{};
    ~Entropy(){OPENSSL_cleanse(bytes.data(),bytes.size());}
};
struct Phrase {
    std::string text;
    ~Phrase(){OPENSSL_cleanse(text.data(),text.size());}
};
inline std::string Identity(const Entropy& secret) {
    Covet identity;
    identity.LoadCrumb(secret.bytes);
    return Core::Hex(identity.PublicArc().value());
}
inline std::string Inspect(std::string_view words,Entropy& secret) {
    try { secret.bytes=Crumb::Decode(words); }
    catch(const std::runtime_error&){throw std::invalid_argument("Check all 12 English Crumbs and their order.");}
    return Identity(secret);
}
inline std::string Inspect(std::string_view words) {
    Entropy secret;
    return Inspect(words,secret);
}

class Session {
    Attune local;
    std::uint64_t seenRx=0,seenTx=0,seenField=0;
    Core::Key me{};
    std::map<Core::Key,Attune::StockScribe> offers;
    std::string mode(const Core::Key& arc) const {
        const auto& p=local.Geometry;
        return p.Blocked(arc)?"Block":p.Pinned(arc)?"Pin":"Align";
    }
    Row Reference(SharedKind kind, const Core::Key& key, const std::string& name) const {
        auto ref=FacetReference(key,name,kind);
        Require(bool(ref),"Invalid public name or address.");
        const auto& p=local.Geometry;
        const auto type=key==me?"Self":p.Classification(key)==FacetKind::Scribe?"Scribe":SharedKindName(kind);
        Row row{type,name,Core::Hex(key),{},EncodeShared(*ref),mode(key),{},{},{}};
        if(type=="Scribe"){
            if(p.ShellBlocked(key))row.Info="Excluded";
            else if(local.Udp && p.Resolved(key))row.Info="Live";
            else if(p.ScribeEndpoint(key))row.Info="Ready";
        }
        if(kind==SharedKind::Worm && !p.HasWorm(key))row.Info="Locator";
        if(kind==SharedKind::Field && local.Geometry.HasField(key)){
            row.Continuum=p.Purging(key)?"pending":std::to_string(p.Continuum(key,me));
            const auto d=local.Geometry.Describe(key);
            row.Currency=d.Currency;row.Held=std::to_string(d.Held);row.Mass=std::to_string(d.Mass);
            row.Info=std::to_string(d.Held)+" "+d.Currency+" / "+std::to_string(d.Mass)+" total";
        }
        return row;
    }
public:
    // An empty createName always means open only, never replace.
    Session(const std::filesystem::path& path,const std::string& createName,const Entropy* restore=nullptr,
            std::string_view stock={},std::string_view legacyAccent={}) {
        Entropy secret;
        if (!createName.empty()) {
            Name(createName);
            CheckInvokePath(path,true);
            secret.bytes=restore?restore->bytes:Crumb::Random();
            Crumb::Create(path,secret.bytes,std::nullopt);
        } else {
            CheckInvokePath(path,false);
            Require(Crumb::Passwordless(path),"Protected profile. Use its original app.");
            secret.bytes=Crumb::Unlock(path,"");
        }
        local.Custody.LoadCrumb(secret.bytes);
        me=local.Custody.PublicArc().value();
        local.OpenInvoke(path);
        if(!createName.empty())local.Custody.RenameIdentity(me,createName);
        if(!local.Custody.Preferences().empty() && !stock.empty()){
            // Upgrade an existing profile without replaying a public roster.
            // Let the same parser read ALL public routes into a detached Prism.
            Attune defaults;
            defaults.ParseProfile(stock);
            offers=defaults.StockScribes();
            if(local.PhotonRows.empty())local.PhotonRows=defaults.PhotonRows;
            if(local.GlassAccent.empty())
                local.GlassAccent=Attune::ValidAccent(legacyAccent)?std::string(legacyAccent):defaults.GlassAccent;
        }
        local.ConjurePortable(stock);
        seenField=local.Geometry.FieldRevision();
    }
    unsigned Flux() const {return local.GlassFlux;}
    void SaveFlux(int level){
        Require(level>=0 && level<=3,"Choose a Flux level.");
        const auto before=local.GlassFlux;
        if(before==static_cast<unsigned>(level))return;
        local.GlassFlux=static_cast<unsigned>(level);
        if(!local.Recite()){
            local.GlassFlux=before;
            throw std::runtime_error("save");
        }
    }
    // Coalesce activity between polls, without draining or enabling packet capture.
    int Lights(){
        int flags=0;
        if(local.Udp){
            const auto& totals=local.Udp->TrafficTotals();
            if(totals.Rx!=seenRx)flags|=1;
            if(totals.Tx!=seenTx)flags|=2;
            seenRx=totals.Rx;seenTx=totals.Tx;
        }
        if(seenField!=local.Geometry.FieldRevision()){
            flags|=4;
            seenField=local.Geometry.FieldRevision();
        }
        return flags;
    }
    const std::string& Accent() const {return local.GlassAccent;}
    void SaveAccent(const std::string& color){
        Require(Attune::ValidAccent(color),"Use a six-digit RGB accent.");
        const auto before=local.GlassAccent;
        if(color==before)return;
        local.GlassAccent=color;
        if(!local.Recite()){
            local.GlassAccent=before;
            throw std::runtime_error("save");
        }
    }
    std::vector<std::string> Offers() const {
        std::vector<std::string> entries;
        for(const auto& [arc,scribe]:offers)
            if(arc!=me && !local.Geometry.Contains(arc))
                entries.insert(entries.end(),{Core::Hex(arc),scribe.Name});
        return entries;
    }
    void PinDefault(const Core::Key& arc){
        const auto it=offers.find(arc);
        Require(it!=offers.end() && !local.Geometry.Contains(arc) && arc!=me,"Choose a missing stock Scribe.");
        Require(!it->second.Reserved || local.Geometry.PinnedShards().size()<local.Geometry.ShellCapacity(),
                "All Scribes are chosen. Release one or enlarge the Shell.");
        if(!local.PinStockScribe(arc,it->second))throw std::runtime_error("save");
    }
    std::string Arc() const { return Core::Hex(me); }
    void Reveal(Phrase& words) const {
        const auto path=local.InvokePath();
        Require(Crumb::Passwordless(path),"Protected profile. Use its original app.");
        Entropy secret;
        secret.bytes=Crumb::Unlock(path,"");
        Require(Identity(secret)==Arc(),"Profile changed. Reopen the app.");
        words.text=Crumb::Words(secret.bytes);
    }
    std::vector<Row> Rows() const {
        const auto& p=local.Geometry;
        std::vector<Row> out{Reference(SharedKind::Mowsie,me,local.Custody.Name(me))};
        for(const auto& record:p.Records())
            out.push_back({"Worm",record.Name,Core::Hex(record.Address),{},{},mode(record.Address),{},{},{}});
        for(const auto& [arc,name]:p.Named()) {
            if(arc==me)continue;
            switch(p.Classification(arc)){
                case FacetKind::Worm:
                    if(!p.HasWorm(arc))out.push_back(Reference(SharedKind::Worm,arc,name));
                    break;
                case FacetKind::Field: out.push_back(Reference(SharedKind::Field,arc,name)); break;
                case FacetKind::Scribe:
                case FacetKind::Mowsie: out.push_back(Reference(SharedKind::Mowsie,arc,name)); break;
                default: break;
            }
        }
        return out;
    }
    std::string Follow(std::string_view text) {
        const auto item=DecodeShared(text);
        Require(bool(item),"Use a Mowsie, Field or Worm reference.");
        Require(item->Address!=me,"This is your own address.");
        auto& p=local.Geometry;
        const auto* label=p.NameFor(item->Address);
        Require(!label || label->empty(),"This Arc is already in Prism.");
        Require(Compatible(item->Kind,p.Classification(item->Address)) && !p.Blocked(item->Address),"That Arc is unavailable.");
        Require(p.Contains(item->Address) || p.FacetCount()<Prism::FacetLimit,"Prism is full.");
        if(!local.Follow(*item))throw std::runtime_error("save");
        return Core::Hex(item->Address);
    }
    std::string Worm(const std::string& name) {
        Name(name);
        auto& p=local.Geometry;
        Require(p.WormCount()<Prism::PrivateWormLimit,"Worm limit reached.");
        const auto owner=local.Custody.Name(me);
        auto prepared=local.Custody.CreateWorm(owner,me,name);
        const auto id=p.CommitCreated(std::move(prepared),me,owner);
        local.Flush();
        return Core::Hex(id);
    }
    std::string Field(const std::string& name,const std::string& currency,std::int64_t supply) {
        Name(name); Name(currency);
        Require(supply>0 && supply<=UINT32_MAX,"Supply must be between 1 and 4,294,967,295.");
        const auto field=local.Geometry.PrimeField(Core::Field::Amber(name,currency,supply,me));
        local.RememberField(field);
        local.SaveSingularity(field);
        local.Flush();
        return Core::Hex(field);
    }
    void Note(const Core::Key& arc,const std::string& text) {
        auto& p=local.Geometry;
        Require(p.HasWorm(arc) && !p.Blocked(arc),"Choose a local Worm.");
        Require(!text.empty() && text.size()<=512 && Core::ValidUtf8(text),"Use 1 to 512 UTF-8 bytes.");
        WormMessage msg;
        std::copy_n(me.begin(),msg.SenderPrefix.size(),msg.SenderPrefix.begin());
        // Same convention as the desktop Portal. A single complete public
        // reference is a Facet; surrounding prose remains ordinary text.
        if(auto ref=DecodeShared(text)){
            Require(!p.Blocked(ref->Address),"This Facet is blocked.");
            Require(Compatible(ref->Kind,p.Classification(ref->Address)),"That Arc belongs to a different kind of Facet.");
            msg.Kind=WormKind::Facet;
            msg.Payload=std::move(ref->Wire);
        }else{
            msg.Kind=WormKind::Text;
            msg.Payload.assign(text.begin(),text.end());
        }
        auto update=p.Prepare(arc,std::move(msg));
        if(local.Udp)local.Udp->Publish(update.Packet);
        p.Commit(arc,std::move(update));
        local.Flush();
    }
    void Rename(const std::string& name){
        Name(name);
        const auto old=local.Custody.Name(me);
        local.Custody.RenameIdentity(me,name);
        local.Geometry.SetName(me,name);
        if(!local.Recite()){
            local.Custody.RenameIdentity(me,old);
            local.Geometry.SetName(me,old);
            throw std::runtime_error("save");
        }
        local.RefreshHeartbeat(false);
    }
    void Merit(const Core::Key& key,const std::string& mode){
        auto& p=local.Geometry;
        const auto* name=p.NameFor(key);
        const auto kind=p.Classification(key);
        Require(key!=me && name && (kind==FacetKind::Mowsie || kind==FacetKind::Scribe ||
            kind==FacetKind::Field || kind==FacetKind::Worm),"Choose a Facet, not your Prism.");
        Require(mode=="Pin" || mode=="Align" || mode=="Block","Unknown Merit.");
        const auto old=p.State(key);
        if(!local.SetFacetInterest(key,mode=="Pin"?Mode::Retained:mode=="Block"?Mode::Blocked:Mode::Transient,*name)){
            p.SetInterest(key,old);
            throw std::runtime_error("save");
        }
    }
    std::vector<std::string> Shell() const {
        const auto& p=local.Geometry;
        std::vector<std::string> result{std::to_string(p.ShellCapacity())};
        for(const auto& seat:p.Shell()){
            result.insert(result.end(),{Core::Hex(seat.Arc),seat.Reserved?"reserved":"auto"});
        }
        return result;
    }
    void Reserve(const Core::Key& key,bool reserve){
        auto& p=local.Geometry;
        Require(key!=me && !p.Blocked(key) && p.Classification(key)==FacetKind::Scribe,
                "Choose an unblocked Scribe.");
        Require(!reserve || p.Reserved(key) || p.PinnedShards().size()<p.ShellCapacity(),
                "All Scribes are chosen. Release one or enlarge the Shell.");
        local.SetReservation(key,reserve);
    }
    void ExcludeFromShell(const Core::Key& key,bool exclude){
        auto& p=local.Geometry;
        Require(key!=me && !p.Blocked(key) && p.Classification(key)==FacetKind::Scribe,
                "Choose an unblocked Scribe.");
        local.SetShellInterest(key,exclude?Mode::Blocked:Mode::Transient);
    }
    void ResizeShell(int slots){
        Require(slots>0 && slots<=static_cast<int>(Prism::MaxShell),"Choose 1 to 10 seats.");
        Require(static_cast<std::size_t>(slots)>=local.Geometry.PinnedShards().size(),"Release a chosen Scribe first.");
        local.SetShellCapacity(static_cast<std::size_t>(slots));
    }
    // The foreground Observer services one socket for the entire Shell.
    // A blank roster can still listen. No per-peer session is required.
    void Foreground(){
        if(local.Udp)return;
        local.OpenNetwork("0.0.0.0",0);
        try{local.Bootstrap();}
        catch(...){local.Udp.reset();throw;}
    }
    // Explicit endpoints for isolated native fixtures, not exposed over JNI.
    void ConnectPinned(){
        Require(!local.Udp,"Disconnect first.");
        std::vector<Core::Key> peers;
        for(const auto& arc:local.Geometry.Scribes())
            if(local.Geometry.Selected(arc) && !local.Geometry.ShellBlocked(arc) && local.Geometry.ScribeEndpoint(arc))peers.push_back(arc);
        Require(!peers.empty(),"Pin a Scribe with a saved address first.");
        local.OpenNetwork("0.0.0.0",0);
        try{
            for(const auto& peer:peers){
                if(local.Geometry.Reserved(peer))local.Contact(peer);
                else if(const auto origin=local.Geometry.ScribeEndpoint(peer))local.Udp->Announce(*origin);
            }
        }
        catch(...){local.Udp.reset();throw;}
    }
    // Foreground test sessions only. No Scribe role.
    void Connect(const std::string& address,int port){
        Require(port>0 && port<=65535,"Use a port from 1 to 65535.");
        const auto endpoint=Origin::Pack({address,static_cast<std::uint16_t>(port)});
        Require(endpoint && endpoint->Specified(),"Enter a numeric IPv4 address.");
        Require(!local.Udp,"Disconnect first.");
        local.OpenNetwork("0.0.0.0",0);
        try{local.Udp->Announce(*endpoint);}
        catch(...){local.Udp.reset();throw;}
    }
    void Disconnect(){
        if(!local.Udp)return;
        local.Udp.reset();
        seenRx=seenTx=0;
        local.Flush();
    }
    std::string Link() const {
        if(!local.Udp)return "";
        bool saved=false;
        for(const auto& seat:local.Geometry.Shell()){
            if(seat.Live)return "live";
            if(seat.Route)saved=true;
        }
        return saved?"remembered":"seeking";
    }
    bool Online() const {return Link()=="live";}
    void RequireRoute() const {
        const auto status=Link();
        Require(status=="live" || status=="remembered","No Scribe route yet. The Shell is looking.");
    }
    void Poll(){
        if(!local.Udp)return;
        local.PollNetwork({});
        local.Service(Prism::Clock::now(),{});
    }
    void Sync(const Core::Key& field){
        RequireRoute();
        Require(local.Geometry.Classification(field)==FacetKind::Field && !local.Geometry.Blocked(field),"Choose a Field.");
        Require(!local.Geometry.Purging(field),"Purge already requested.");
        local.RequestField(field);
    }
    void Purge(const Core::Key& field,int expected){
        RequireRoute();
        auto& p=local.Geometry;
        Require(p.HasField(field) && !p.Blocked(field) && !p.Purging(field),"Choose an active Field.");
        const auto cusp=p.Continuum(field,me);
        Require(expected>=0 && static_cast<unsigned>(expected)==cusp,"Continuum changed. Check the Field.");
        Require((cusp/10+1)*10<=UINT16_MAX,"Continuum limit reached.");
        local.RequestField(field,true);
    }
    void Recipient(const Core::Key& key) const {
        auto& p=local.Geometry;
        RequireRoute();
        Require(key!=me && !p.Blocked(key) && (p.Classification(key)==FacetKind::Mowsie ||
            p.Classification(key)==FacetKind::Scribe),"Choose an active recipient.");
    }
    void Scale(const Core::Key& id,const Core::Key& to){
        Recipient(to);
        auto& p=local.Geometry;
        const auto* secret=p.ScaleFor(id);
        Require(secret && !p.Blocked(id),"Worm unavailable.");
        auto packet=local.Custody.GrowWormAs(me,local.Custody.Name(me),to,*secret);
        p.RememberScale(packet,true);
        local.Udp->Dispatch(packet.Wire(),p.ScribeEndpoint(to));
        p.ScaleNotice(id,me);
        local.Flush();
    }
    std::size_t MemoLimit(const Core::Key& field,const Core::Key& to) const {
        return local.NeedsGluon(field,to)?Core::GluonTextBytes:Core::InlineTextBytes;
    }
    void Send(const Core::Key& field,const Core::Key& to,std::int64_t amount,const std::string& text){
        Recipient(to);
        auto& p=local.Geometry;
        Require(p.HasField(field) && !p.Blocked(field) && local.Custody.CanSign(field,me),"Field unavailable.");
        Require(amount>0 && amount<=UINT32_MAX && static_cast<std::uint64_t>(amount)<=p.Balance(field,me),"Check the amount and balance.");
        auto payload=text;
        if(const auto ref=DecodeShared(text)){
            Require(!p.Blocked(ref->Address) && Compatible(ref->Kind,p.Classification(ref->Address)),"Facet unavailable.");
            payload.assign(1,static_cast<char>(Core::FacetMarker));
            payload.append(reinterpret_cast<const char*>(ref->Wire.data()),ref->Wire.size());
        }else Require(text.size()<=Core::InlineTextBytes && Core::ValidUtf8(text),"Use up to 54 UTF-8 bytes.");
        const auto outcome=local.Submit({field,me,to,static_cast<std::uint64_t>(amount),payload});
        Require(outcome.Result==Core::Notice::Advanced || outcome.Result==Core::Notice::Collapsed,
                "Not admitted locally. Check the Field before retrying.");
        local.Flush();
    }
    // Direction belongs to this profile, never to the apparent author of a
    // message. No movement for self, zero or other observers' transfers.
    int Direction(const Core::Quark& q) const {
        if(!q.Salt || q.Sender==q.Recipient)return 0;
        return q.Recipient==me?1:q.Sender==me?-1:0;
    }
    std::string Render(const Prism::Tail& tail,bool signedAmount=false) const {
        if(const auto* msg=std::get_if<WormMessage>(&tail.Evidence)){
            if(msg->Kind==WormKind::Text)return {msg->Payload.begin(),msg->Payload.end()};
            if(msg->Kind==WormKind::Scale)return "Scale";
            if(msg->Kind==WormKind::Facet)if(auto ref=DecodeEvidenceReference(msg->Payload))return EncodeShared(*ref);
            return "Attachment";
        }
        if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){
            const auto text=Core::ExtractInlineText(q->Tail).value_or("");
            auto unit=local.Geometry.HasField(tail.Arc)?local.Geometry.Describe(tail.Arc).Currency:"Salt";
            // Format only the displayed quantity, never the unit, memo or signed JNI units.
            auto amount=std::to_string(q->Salt);
            for(auto end=amount.size();end>3;end-=3)amount.insert(end-3,1,',');
            if(signedAmount){
                const int direction=Direction(*q);
                if(direction)amount.insert(0,direction>0?"+":"−");
            }
            return amount+" "+unit+(text.empty()?"":" · "+text);
        }
        return "AntiMatter";
    }
    // Keep the original message kind across JNI. An old text Tail that
    // happens to resemble a reference is never a typed incoming Facet.
    void Append(std::vector<std::string>& out,const Prism::Tail& tail,bool typed,bool signedAmount=false) const {
        out.push_back(Render(tail,signedAmount));
        if(typed){
            const auto* m=std::get_if<WormMessage>(&tail.Evidence);
            if(m)out.emplace_back(m->Kind==WormKind::Facet?"Facet":m->Kind==WormKind::Scale?"Scale":"");
            else if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){
                const auto ref=DecodeEvidenceReference(Core::FacetPayload(q->Tail));
                out.emplace_back(ref?"Quark:"+EncodeShared(*ref):"Quark");
            }else out.emplace_back("AntiMatter");
        }
    }
    // Arrival order, not a new ledger. A Worm prefix is a hint, not proof of identity.
    std::vector<std::string> Feed(bool typed=false) const {
        const auto& p=local.Geometry;
        std::vector<std::string> out;
        for(const auto& tail:p.Tails()){
            if(p.Blocked(tail.Arc))continue;
            std::optional<Core::Key> who;
            if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence))who=q->Sender;
            else if(const auto* proof=std::get_if<Core::CompactAntiMatter>(&tail.Evidence))who=proof->Sender;
            else{
                const auto& prefix=std::get<WormMessage>(tail.Evidence).SenderPrefix;
                for(const auto& [key,label]:p.Named())if(std::equal(prefix.begin(),prefix.end(),key.begin())){
                    if(who && *who!=key){who.reset();break;}
                    who=key;
                }
            }
            if(who && p.Blocked(*who))continue;
            out.insert(out.end(),{Core::Hex(tail.Arc),who?Core::Hex(*who):""});
            if(typed){
                // JNI Feed: Arc, sender hint, signed units, original body, kind.
                // Never infer an amount from a memo or the current balance.
                std::string units;
                if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){
                    const int direction=Direction(*q);
                    if(direction)units=(direction<0?"-":"")+std::to_string(q->Salt);
                }
                out.push_back(std::move(units));
            }
            Append(out,tail,typed);
        }
        return out;
    }
    std::vector<std::string> Tails(const Core::Key& arc,bool typed=false) const {
        const auto& p=local.Geometry;
        std::vector<std::string> out;
        const auto keys=local.Custody.IdentityKeys();
        auto visible=p.CurrentTails(arc,keys);
        // A merged rolling head is not a timeline. Match the Feed's local
        // observation order for still-visible Worm messages. Older entries
        // outside local history keep their relative order at the top.
        if(p.HasWorm(arc) && visible.size()>1){
            std::map<decltype(WormMessage::TailID),std::size_t> arrival;
            std::size_t n=0;
            for(const auto& t:p.Tails())if(t.Arc==arc)
                if(const auto* msg=std::get_if<WormMessage>(&t.Evidence))arrival[msg->TailID]=++n;
            auto rank=[&](const Prism::Tail& t){
                const auto it=arrival.find(std::get<WormMessage>(t.Evidence).TailID);
                return it==arrival.end()?std::size_t{}:it->second;
            };
            std::stable_sort(visible.begin(),visible.end(),[&](const auto& a,const auto& b){
                return rank(a)<rank(b);
            });
        }
        // History carries the sender alongside the message it came from,
        // including entries outside the bounded feed. A Worm prefix is a
        // display hint, not an individual signature or a routing identity.
        std::optional<WormRecord> inviter;
        if(typed && p.HasWorm(arc)){
            for(const auto& record:p.Records())if(record.Address==arc && record.Incoming){
                inviter=record;break;
            }
        }
        for(const auto& tail:visible){
            if(typed){
                std::optional<Core::Key> author;
                std::string name;
                if(const auto* msg=std::get_if<WormMessage>(&tail.Evidence)){
                    const auto& hint=msg->SenderPrefix;
                    bool ambiguous=false;
                    const auto match=[&](const Core::Key& key,const std::string& label){
                        if(!std::equal(hint.begin(),hint.end(),key.begin()))return;
                        if(author && *author!=key){ambiguous=true;return;}
                        author=key;name=label;
                    };
                    if(inviter && !inviter->Peer.empty())match(inviter->PeerArc,inviter->Peer);
                    for(const auto& [key,label]:p.Named()){
                        if(!std::equal(hint.begin(),hint.end(),key.begin()))continue;
                        const auto kind=p.Classification(key);
                        if(key==me || kind==FacetKind::Mowsie || kind==FacetKind::Scribe)match(key,label);
                    }
                    if(ambiguous || !author){
                        author.reset();
                        name="Arc "+Core::Hex(hint);
                    }
                }else{
                    if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence))author=q->Sender;
                    else author=std::get<Core::CompactAntiMatter>(tail.Evidence).Sender;
                    if(const auto* label=p.NameFor(*author))name=*label;
                }
                if(author && *author==me)name=local.Custody.Name(me);
                out.push_back(author?Core::Hex(*author):"");
                out.push_back(std::move(name));
            }
            // Keep the four-column history tuple. Unlike Feed, history
            // presents the signed amount directly in its display column.
            Append(out,tail,typed,/*signedAmount=*/typed);
        }
        return out;
    }
};

// Only a public Arc is stored in the selector. An existing first profile stays
// exactly where older builds put it, including its matching Glyph.
namespace Profiles {
namespace fs=std::filesystem;
inline fs::path Path(const fs::path& root,const std::string& arc) {
    auto first=root/"Relic.invoke";
    if(arc.empty())return first;
    Require(arc.size()==64 && Core::Hex(Key(arc))==arc,"Invalid Prism selection.");
    if(!Crumb::Exists(first)){
        Require(!fs::exists(root/"Active"),"Original Prism is missing.");
        return first; // fresh installation: recover in the primary folder
    }else{
        const auto original=Crumb::PublicIdentity(first);
        Require(!original.empty(),"Cannot identify the original Prism.");
        if(original==arc)return first;
    }
    return root/arc/"Relic.invoke";
}
inline std::unique_ptr<Session> Open(const fs::path& root,const std::string& name,
                                     std::string_view stock={},std::string_view legacyAccent={}) {
    std::string arc;
    if(fs::exists(root/"Active")){
        std::ifstream in(root/"Active",std::ios::binary);
        arc.resize(64);
        Require(bool(in.read(arc.data(),64)) && in.peek()==EOF,"Cannot read Prism selection.");
    }
    auto path=Path(root,arc);
    if(!name.empty()){
        Require(arc.empty(),"Prism already exists.");
        if(::mkdir(root.c_str(),0700)!=0 && errno!=EEXIST)throw std::runtime_error("folder");
    }else if(!Crumb::Exists(path)){
        Require(arc.empty(),"Selected Prism is missing.");
        return nullptr;
    }
    if(!arc.empty())Require(Crumb::PublicIdentity(path)==arc,"Prism address mismatch.");
    auto current=std::make_unique<Session>(path,name,nullptr,stock,legacyAccent);
    Require(arc.empty() || current->Arc()==arc,"Prism address mismatch.");
    return current;
}
inline void Recover(std::unique_ptr<Session>& current,const fs::path& root,
                    std::string_view words,std::string_view expected,std::string_view stock={}) {
    Entropy secret;
    const auto arc=Inspect(words,secret);
    Require(arc==expected,"Crumbs changed. Check the address again.");
    if(current && current->Arc()==arc)return;
    const auto path=Path(root,arc);
    const bool exists=Crumb::Exists(path);
    if(exists){
        Require(Crumb::PublicIdentity(path)==arc,"Stored Prism does not match.");
    }else if(::mkdir(path.parent_path().c_str(),0700)!=0 && errno!=EEXIST)
        throw std::runtime_error("folder");
    auto next=std::make_unique<Session>(path,exists?"":"Recovered",&secret,stock);
    Require(next->Arc()==arc,"Recovered Prism does not match.");
    next->Rows(); // check projection before committing the selector
    if(current)current->Disconnect();
    const auto pending=root/"Active.next";
    std::ofstream out(pending,std::ios::binary|std::ios::trunc);
    out<<arc;
    out.close();
    if(!out)throw std::runtime_error("selector");
    fs::rename(pending,root/"Active");
    current.swap(next);
}
} // namespace Profiles
} // namespace Phone
