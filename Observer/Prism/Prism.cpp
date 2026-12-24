#include "Observer/Interface/Interface.hpp"
#include "Observer/Lens/List/List.hpp"
#include "Observer/Lens/Window/Window.hpp"
#include "Observer/Lens/Clipboard/Clipboard.hpp"
#include <cstdio>

namespace Mowsie {
    // Catalog group order is presentation only; FacetKind remains unchanged.
    static int DexGroup(int kind){return kind>=1&&kind<=4?kind-1:4;}
    static constexpr int GroupCollection[]={3,4,1,2};
    static int CollectionGroup(int collection){return collection==1?2:collection==2?3:collection==3?0:collection==4?1:4;}
    static constexpr std::string_view GroupNames[]={"Mowsies","Scribes","Worms","Fields"};
    static constexpr std::string_view TailNames[]={"Recent Tails","Worm Tails","Quark Tails","Mowsie Tails","Scribe Tails"};
    static std::vector<List::Section> DexSections(){
        std::vector<List::Section> sections;
        for(int i=0;i<4;++i)sections.push_back({GroupNames[i],true,219+GroupCollection[i],1});
        return sections;
    }
    static std::vector<List::Section> ExpandedSections(int collection){return {{GroupNames[CollectionGroup(collection)],true,219+collection,1,true}};}
    static std::string Possessive(std::string name){return name+(name.ends_with('s')||name.ends_with('S')?"' Tails":"'s Tails");}


    bool Interface::KnownShared(const Relic::SharedObject& item) const {
        const auto& prism=Geometry;
        const auto* label=prism.NameFor(item.Address);
        return label && prism.Pinned(item.Address) &&
            *label==item.Name;
    }

    std::vector<Interface::DexRow> Interface::IdentityRows(bool transient) const {
        std::vector<DexRow> rows;
        const auto& prism=Geometry;
        if(const auto arc=Custody.PublicArc()){
            const auto name=Custody.Name(*arc);
            rows.push_back({name,0,Relic::FacetReference(*arc,name),false,*arc});
        }
        for(const auto& [key,label]:prism.Named()){
            if(Geometry.HasWorm(key) || Geometry.HasField(key) || Custody.OwnsKey(key) || (!prism.Pinned(key) && !transient))continue;
            const auto kind=Geometry.Classification(key);
            if(kind!=Relic::FacetKind::Mowsie&&kind!=Relic::FacetKind::Scribe)continue;
            const int group=kind==Relic::FacetKind::Scribe?1:2;
            rows.push_back({label,group,Relic::FacetReference(key,label),
                prism.Blocked(key),key});
        }
        return rows;
    }
    std::vector<Interface::DexRow> Interface::DexRows() const {
        std::vector<DexRow> rows;
        for(const auto& [key,label]:Geometry.Named()){
            if(Custody.OwnsKey(key))continue;
            const auto kind=Geometry.Classification(key);
            if(kind==Relic::FacetKind::Unknown||(kind==Relic::FacetKind::Worm&&!Geometry.HasWorm(key)))continue;
            const auto shared=kind==Relic::FacetKind::Worm?std::optional<Relic::SharedObject>{}:
                Relic::FacetReference(key,label,kind==Relic::FacetKind::Field?Relic::SharedKind::Field:Relic::SharedKind::Mowsie);
            const auto state=Geometry.State(key);
            rows.push_back({label,static_cast<int>(kind),shared,state==Relic::Mode::Blocked,key,state==Relic::Mode::Transient});
        }
        std::stable_sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){
            if(a.Group!=b.Group)return DexGroup(a.Group)<DexGroup(b.Group);
            // Only people have pin tiers. The local identity is inserted first below.
            if(a.Group==1||a.Group==2){
                if(a.Blocked!=b.Blocked)return !a.Blocked;
                if(a.Transient!=b.Transient)return !a.Transient;
            }
            if(a.Name!=b.Name)return a.Name<b.Name;
            return a.Key<b.Key;
        });
        if(const auto arc=Custody.PublicArc()){
            const int group=Settings.Scribe?2:1;
            const auto name=Custody.Name(*arc);
            const auto at=std::find_if(rows.begin(),rows.end(),[&](const auto& row){return DexGroup(row.Group)>=DexGroup(group);});
            rows.insert(at,{name,group,Relic::FacetReference(*arc,name),false,*arc});
        }
        return rows;
    }


    bool Interface::CatalogRoster() const {return !PortalRecipientMode&&!WormPicker();}

    bool Interface::CatalogPreview() const {
        return CatalogRoster()&&((InPage&&Tab==2&&((Selection>=100&&Selection<200)||(Selection>=220&&Selection<=223)))||PortalTailPreview);
    }

    std::vector<Interface::DexRow> Interface::RosterRows() const {
        auto rows=DexRows();
        if(PortalScope)std::erase_if(rows,[&](const auto& row){return DexGroup(row.Group)!=CollectionGroup(PortalScope);});
        return rows;
    }
    std::optional<Core::Key> Interface::CommittedArc() const {
        if(PortalActiveField>=0&&PortalActiveField<PortalFieldCount())return KnownFields[PortalActiveField].Address;
        if(auto arc=WormKey(PortalActiveWorm))return arc;
        return PortalIdentity;
    }
    std::optional<Interface::DexRow> Interface::PreviewCatalogRow() const {
        if(!CatalogPreview())return {};
        const auto rows=RosterRows();
        if(Selection>=100&&Selection<200&&WormFocus>=0&&WormFocus<static_cast<int>(rows.size()))return rows[WormFocus];
        if(PortalTailPreview&&PortalPreviewKey&&!(Selection>=220&&Selection<=223)){
            const auto at=std::ranges::find(rows,PortalPreviewKey,&DexRow::Key);
            if(at!=rows.end())return *at;
        }
        return {};
    }
    std::optional<Core::Key> Interface::PreviewIdentity() const {
        if(CatalogPreview()){
            const auto row=PreviewCatalogRow();
            if(row&&row->Group<=2&&row->Key&&!Custody.OwnsKey(*row->Key))return row->Key;
            return {};
        }
        return PortalIdentity;
    }
    int Interface::PortalTailCollection() const {
        if(const auto row=PreviewCatalogRow())return row->Key&&Custody.OwnsKey(*row->Key)?0:GroupCollection[DexGroup(row->Group)];
        return CatalogPreview()&&Selection>=220&&Selection<=223?Selection-219:CatalogPreview()&&PortalTailPreview?PortalTailPreview-1:PortalCollection;
    }
    std::vector<int> Interface::CatalogStops() const {
        std::vector<int> stops;const auto rows=RosterRows();
        for(int g=0;g<4;++g){
            if(PortalScope&&g!=CollectionGroup(PortalScope))continue;
            stops.push_back(219+GroupCollection[g]);
            for(int i=0;i<static_cast<int>(rows.size());++i)if(DexGroup(rows[i].Group)==g)stops.push_back(100+i);
        }
        return stops;
    }
    void Interface::PositionPortalContext(bool center){
        if(!CatalogRoster())return;
        const auto arc=CommittedArc();if(!arc)return;
        const auto rows=RosterRows();const auto at=std::ranges::find_if(rows,[&](const auto& row){return row.Key==arc;});
        if(at==rows.end())return;
        WormFocus=static_cast<int>(at-rows.begin());
        const auto layout=BuildWormListLayout();const int room=WormVisible(CurrentTerminalHeight);
        const int line=layout.Lines[WormFocus];
        WormScroll=center?std::clamp(line-room/2,0,std::max(0,layout.TotalLines-room)):
            List::KeepVisible(WormScroll,line,line,room,layout.TotalLines);
    }
    void Interface::ActivateCatalogRow(bool composer){
        const auto rows=RosterRows();if(WormFocus<0||WormFocus>=static_cast<int>(rows.size()))return;
        const auto row=rows[WormFocus];if(!row.Key)return;
        if(Custody.OwnsKey(*row.Key)){SetPortalCollection(0);RenewPortalContext();return;}
        CommitPortalArc(*row.Key,composer);
    }
    void Interface::CommitPortalArc(const Core::Key& key,bool composer,bool center){
        const auto rows=DexRows();const auto row=std::ranges::find(rows,std::optional<Core::Key>(key),&DexRow::Key);
        if(row==rows.end())return;
        const int kind=GroupCollection[DexGroup(row->Group)];
        if(kind==2&&Geometry.ContinuumPending(key))ShowRememberedField(key);
        else if(kind==2&&!Geometry.HasField(key)){
            if(row->Blocked)return;
            try{
                if(Geometry.AwaitingReplacement(key)){if(Udp)Udp->Request(std::span<const Core::Key>(&key,1));}
                else RequestField(key);
            }catch(const std::exception& e){Note(e.what());}
            return;
        }
        if(CommittedArc()!=std::optional<Core::Key>(key)){
            const int scope=PortalScope==kind?PortalScope:0;
            const int scroll=WormScroll;
            SetPortalCollection(kind);PortalScope=scope;WormScroll=scroll;
            if(kind==1){const auto records=Geometry.Records();const auto at=std::ranges::find(records,key,&WormRecord::Address);
                if(at==records.end()){SetPortalCollection(0);return;}PortalActiveWorm=static_cast<int>(at-records.begin())+1;PortalWormTitle=at->Name;}
            else if(kind==2){const auto at=std::ranges::find(KnownFields,key,&CreatedField::Address);
                if(at==KnownFields.end()){SetPortalCollection(0);return;}PortalActiveField=static_cast<int>(at-KnownFields.begin());}
            else PortalIdentity=key;
        }
        PortalTailPreview=0;PortalPreviewKey.reset();
        PositionPortalContext(center);
        if(!row->Blocked)RenewPortalContext();
        Selection=composer&&kind<3&&!row->Blocked&&CanCompose()?205:204;PortalTyping=Selection==205;
        PortalTextCursor=PortalText.size();PortalMemoCursor=PortalMemo.size();
    }


    bool Interface::PortalTitlePreview() const {
        if(const auto row=PreviewCatalogRow()){
            if(row->Key&&Custody.OwnsKey(*row->Key))return PortalCollection!=0;
            return row->Key!=CommittedArc();
        }
        return CatalogPreview()&&(PortalTailCollection()!=PortalCollection||CommittedArc().has_value());
    }

    bool Interface::RootAligned() const {
        return !MeritMode && !PortalScope && PortalCollection==0 && CatalogRoster() &&
               !CommittedArc() && !CatalogPreview() && !PortalPreviewKey && !PortalWormNaming;
    }

    std::optional<Interface::DexRow> Interface::CopyTarget() const {
        if(!CatalogRoster()||MeritMode)return {};
        const auto row=PreviewCatalogRow();
        const auto key=row?row->Key:CatalogPreview()?std::optional<Core::Key>{}:CommittedArc();
        if(!key)return {};
        const auto rows=RosterRows();const auto at=std::ranges::find(rows,key,&DexRow::Key);
        if(at==rows.end()||at->Blocked||!at->Object||at->Group==3)return {};
        return *at;
    }
    void Interface::AlignPortal(){
        if(RootAligned()){
            MeritMode=true;
            PortalTyping=false;
        }else{
            SetPortalCollection(0);
            RenewPortalContext();
        }
        Selection=206;
    }

    void Interface::RenewPortalContext(){
        try{
            if(PortalIdentity){
                if(Udp&&!Geometry.Blocked(*PortalIdentity)){
                    if(PortalCollection==4)Contact(*PortalIdentity);
                    Udp->Request(std::span<const Core::Key>(&*PortalIdentity,1));
                }
            }else if(PortalActiveWorm>0&&WormPasteReady()){
                const auto arc=Geometry.Records()[PortalActiveWorm-1].Address;
                if(Udp)Udp->Request(std::span<const Core::Key>(&arc,1));
                SyncWorm(arc);
            }else if(PortalActiveField>=0&&PortalActiveField<PortalFieldCount()){
                const auto field=KnownFields[PortalActiveField].Address;
                // Re-entering a Field must never replace an outstanding Purge request with Sync.
                if(Geometry.AwaitingReplacement(field)){
                    if(Udp&&!Geometry.Blocked(field))Udp->Request(std::span<const Core::Key>(&field,1));
                }else SyncSelectedField();
            }
            else if(!PortalScope&&PortalCollection==0)RefreshHeartbeat(true);
        }catch(const std::exception& e){Note(e.what());}
    }

    bool Interface::PortalRowDisabled(int index) const {
        if(index<0||index>=PeerRowCount())return true;
        if(!CatalogRoster())return InviteChoices()[static_cast<std::size_t>(index)].Blocked;
        if(CatalogRoster()){
            const auto row=RosterRows()[static_cast<std::size_t>(index)];
            if(MeritMode&&row.Key&&Custody.OwnsKey(*row.Key))return true;
        }
        return false;
    }

    int Interface::SelectablePortalRow(int start,int direction) const {
        const int count=PeerRowCount();
        for(int i=start;i>=0&&i<count;i+=direction)
            if(!PortalRowDisabled(i))return i;
        return -1;
    }

    // Resolve the 8-byte message sender hint against locally known identities.
    // The sender prefix is an attribution HINT inside a group-signed Worm,
    // not an individual per-message Ed25519 signature. Unknown prefixes are
    // shown as a short Arc rather than falsely calling every remote sender Wormhole.
    std::string Interface::WormSenderName(const WormRecord& record,
                               const std::array<Core::Byte,8>& prefix) const {
        const auto matches=[&](const Core::Key& key){
            return std::equal(prefix.begin(),prefix.end(),key.begin());
        };
        if(const auto arc=Custody.PublicArc();arc && matches(*arc))return Custody.Name(*arc);
        if(matches(record.PeerArc)&&!record.Peer.empty()){
            return record.Peer; // signed sender name from the opened Wormhole
        }
        for(const auto& [arc,peer]:Geometry.Named())
            if(matches(arc)&&!peer.empty())return peer;
        return "Arc "+Hex(prefix).substr(0,8);
    }


    std::vector<Interface::InviteChoice> Interface::InviteChoices() const {
        std::vector<InviteChoice> result;
        const auto active=Custody.PublicArc();
        for(const auto& row:IdentityRows()){
            const auto& key=*row.Key;
            if(PortalRecipientMode && Custody.OwnsKey(key))continue;
            if(PortalCollection==1 && active && key==*active)continue;
            if(row.Group==1 && Custody.OwnsKey(key))continue;
            result.push_back({row.Name,row.Group==1||(row.Group==0&&Settings.Scribe),key,row.Blocked,row.Group==0});
        }
        std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){
            if(a.IsCore!=b.IsCore)return !a.IsCore;
            if(a.IsOwn!=b.IsOwn)return a.IsOwn;
            if(a.Blocked!=b.Blocked)return !a.Blocked;
            return a.Name<b.Name;
        });
        return result;
    }


    bool Interface::WormPicker() const {return PortalWormPicking;}


    bool Interface::WormPasteReady() const {
        const auto records=Geometry.Records();
        return PortalActiveWorm>0&&PortalActiveWorm<=static_cast<int>(records.size())&&
            !Geometry.Blocked(records[static_cast<std::size_t>(PortalActiveWorm-1)].Address);
    }
    // Preview does not change the committed destination. Only the editor
    // itself can dismiss preview; Paste, Send, Scale and Purge stay gated.
    bool Interface::CanCompose() const {
        if(MeritMode)return false;
        if(PortalWormNaming||PortalCollection==0)return true;
        if(PortalCollection==1)return WormPasteReady();
        return PortalCollection==2&&PortalActiveField>=0&&PortalActiveField<PortalFieldCount()&&
               !Geometry.Blocked(KnownFields[PortalActiveField].Address)&&
               !Geometry.ContinuumPending(KnownFields[PortalActiveField].Address);
    }
    void Interface::FocusComposer(int id){
        if(!CanCompose()||(id==207&&!PortalEconomicComposer()))return;
        InPage=true;Selection=id;PortalTyping=id==205;
        if(PortalWormNaming)return;
        PortalWormPicking=false;PortalRecipientMode=false;
        PortalMouseTail=0;PortalTailPreview=0;PortalPreviewKey.reset();
        ClipboardNotice.clear();
        if(CommittedArc())PositionPortalContext();
        else WormFocus=WormScroll=0;
        // No SetPortalCollection/AlignPortal: preserve draft, target and cursor.
    }
    bool Interface::PortalActionReady(int id) const {
        const bool spawn=SpawnAction();
        const bool naming=spawn&&PortalWormNaming;
        if(id==206)return true;
        if(id==209)return !MeritMode&&(spawn||CopyTarget().has_value());
        if(id==205&&naming)return true;
        if(id==212&&naming)return !PortalWormTitle.empty();
        if(id==210)return RootAligned()&&!PortalTitlePreview();
        if(id==215)return PortalCollection==2&&PortalActiveField>=0&&PortalActiveField<PortalFieldCount()&&!PortalTitlePreview()&&!Geometry.Blocked(KnownFields[PortalActiveField].Address);
        if((MeritMode||PortalTitlePreview())&&(id==201||id==202||id==205||id==207||id==208||id==212))return false;
        switch(id){
            case 201:return PortalCollection==1&&WormPasteReady();
            case 202:return PortalCollection==1&&WormPasteReady();
            case 205:return CanCompose();
            case 212:return PortalActionReady(205);
            case 208:case 207:return PortalEconomicComposer()&&CanCompose();
            default:return true;
        }
    }
    int Interface::PortalLeftAction() const {
        return PortalActiveWorm>0?201:PortalActiveField>=0?208:209;
    }
    bool Interface::SpawnAction() const {
        return !MeritMode&&(PortalWormNaming||(!CommittedArc()&&CatalogRoster()&&PortalTailCollection()==1));
    }

    // Open selects PrivateScales; Paste is a focus-only action, never a second roster.


    Interface::WormListLayout Interface::BuildWormListLayout() const {
        WormListLayout result;
        if(CatalogRoster())for(const auto& row:RosterRows())result.Groups.push_back(PortalScope?0:DexGroup(row.Group));
        else for(const auto& row:InviteChoices())result.Groups.push_back(row.IsCore?1:0);
        std::vector<List::Row> rows;
        for(const int group:result.Groups)rows.push_back({"",group});
        const auto sections=CatalogRoster()?(PortalScope?ExpandedSections(PortalScope):DexSections()):std::vector<List::Section>{{"Mowsies"},{"Scribes"}};
        const auto geometry=List::Measure(rows,sections);
        result.Lines=geometry.Lines;result.Roofs=geometry.Roofs;result.Floors=geometry.Floors;result.TotalLines=geometry.TotalLines;
        return result;
    }


    Interface::WormUiEvent Interface::WormTailView(const Core::Key& arc,const Relic::WormMessage& message) const {
        const auto records=Geometry.Records();
        const auto record=std::ranges::find(records,arc,&WormRecord::Address);
        const auto sender=record==records.end()?"Arc "+Hex(message.SenderPrefix).substr(0,8):WormSenderName(*record,message.SenderPrefix);
        const auto arcKey=Custody.PublicArc();
        const bool own=arcKey && std::equal(message.SenderPrefix.begin(),message.SenderPrefix.end(),arcKey->begin());
        if(message.Kind==Relic::WormKind::Text)return {WormUiEvent::Type::Text,std::string(message.Payload.begin(),message.Payload.end()),Relic::SharedKind::Mowsie,{},false,own,sender};
        if(message.Kind==Relic::WormKind::Scale)
            return {WormUiEvent::Type::Invite,record==records.end()?"Worm":record->Name,Relic::SharedKind::Mowsie,{},true,own,sender};
        if(message.Kind==Relic::WormKind::Facet)if(auto decoded=Relic::DecodeEvidenceReference(message.Payload)){
            return {WormUiEvent::Type::Object,decoded->Name,decoded->Kind,decoded,KnownShared(*decoded),own,sender};
        }
        return {WormUiEvent::Type::Text,"[binary evidence]",Relic::SharedKind::Mowsie,{},false,own,sender};
    }
    std::vector<Relic::Prism::Tail> Interface::WormTailRows(int worm) const {
        const auto records=Geometry.Records();
        if(worm<=0||worm>static_cast<int>(records.size()))return {};
        const auto& record=records[static_cast<std::size_t>(worm-1)];
        auto rows=Geometry.CurrentTails(record.Address,Custody.IdentityKeys());
        if(record.Incoming)if(auto inviter=Relic::FacetReference(record.PeerArc,record.Peer)){
            const auto present=std::ranges::any_of(rows,[&](const auto& tail){
                const auto* msg=std::get_if<Relic::WormMessage>(&tail.Evidence);
                return msg&&msg->Kind==Relic::WormKind::Facet&&msg->Payload==inviter->Wire;
            });
            if(!present){
                Relic::WormMessage m;m.Kind=Relic::WormKind::Facet;m.Payload=inviter->Wire;
                std::copy_n(record.PeerArc.begin(),8,m.SenderPrefix.begin());
                rows.insert(rows.begin(),Relic::Prism::Tail{record.Address,std::move(m)});
            }
        }
        return rows;
    }
    std::optional<Interface::WormUiEvent> Interface::WormTailAt(int index) const {
        const auto rows=WormTailRows(PortalActiveWorm);
        if(index<0 || index>=static_cast<int>(rows.size()))return {};
        const auto& tail=rows[static_cast<std::size_t>(index)];
        if(const auto* message=std::get_if<Relic::WormMessage>(&tail.Evidence))return WormTailView(tail.Arc,*message);
        return {};
    }
    void Interface::SeedWormWindow() {WormEventFocus=-1;WormEventScroll=0;}


    std::optional<Relic::Origin> Interface::WormEndpoint(const Core::Key& peer) const {
        return Geometry.ScribeEndpoint(peer);
    }


    void Interface::CommitSpawn(){
        if(!PortalWormNaming)return;
        if(PortalWormTitle.empty()){RejectUnnamedWorm();return;}
        const auto owner=Custody.PublicArc();
        if(!owner){Note("Configure a public identity before Spawn");return;}
        try{
            if(Geometry.WormCount()>=Relic::Prism::PrivateWormLimit)throw std::runtime_error("Worm limit reached (64)");
            auto prepared=Custody.CreateWorm(Settings.MowsieName,*owner,PortalWormTitle);
            const auto arc=Geometry.CommitCreated(std::move(prepared),*owner,Settings.MowsieName);
            SaveGeometry();
            PortalWormNaming=false;PortalWormTitle.clear();PortalTyping=false;
            const auto rows=RosterRows();const auto at=std::ranges::find(rows,std::optional<Core::Key>(arc),&DexRow::Key);
            if(at!=rows.end()){WormFocus=static_cast<int>(at-rows.begin());Selection=100+WormFocus;ClampWormScroll(CurrentTerminalHeight);}
            else Selection=220;
            Note("Worm created");
        }catch(const std::exception& e){Note(e.what());}
    }

    void Interface::RejectUnnamedWorm(){
        Note("Name the Worm before Scale");
    }


    bool Interface::GrowSelectedWorm(const InviteChoice& target){

        if(target.Blocked || (target.Recipient && Geometry.Blocked(*target.Recipient))){Note("Blocked Facet");return false;}
        if(!target.Recipient||Custody.OwnsKey(*target.Recipient)){Note("Choose another Scale recipient");return false;}
        const auto endpoint=WormEndpoint(*target.Recipient);
        if(!Udp){Note("No live UDP socket");return false;}
        if(!Custody.PublicArc()){
            Note("Configure and sign your public identity before Scale");return false;
        }
        try {
            Relic::Scale packet;
            if(!WormPasteReady()){Note("Choose a Worm before Scale");return false;}
            const auto existing=Geometry.Records()[static_cast<std::size_t>(PortalActiveWorm-1)];
            const auto channel=existing.Address;
            const auto* privateScale=Geometry.ScaleFor(channel);
            if(!privateScale||!Custody.OwnsKey(existing.Owner)){Note("Worm secret or owner not loaded");return false;}
            const auto name=Custody.Name(existing.Owner);
            packet=Custody.GrowWormAs(existing.Owner,name,*target.Recipient,*privateScale);
            // Send only to the intended endpoint. UDP send success is not receipt.
            Geometry.RememberScale(packet,true);
            Udp->Dispatch(packet.Wire(),endpoint);
            SaveGeometry();
            Geometry.ScaleNotice(channel,existing.Owner);
            PortalWormPicking=false;PositionPortalContext();
            // After a new Wormhole is grown, the next keystroke is a message.
            Selection=204;
            return true;
        }catch(const std::exception& e){
            Note(std::string("Wormhole not sent: ")+e.what());return false;
        }
    }


    void Interface::SubmitWormLocal(){
        if(PortalActiveWorm<=0||
           PortalActiveWorm>static_cast<int>(Geometry.Records().size())){
            Note("Open the named Wormhole before sending");return;
        }
        const auto record=Geometry.Records()[static_cast<std::size_t>(PortalActiveWorm-1)];
        if(!Udp){Note("No live UDP socket");return;}
        if(Geometry.Blocked(record.Address)){Note("Blocked Worm");return;}
        if(!Geometry.HasWorm(record.Address)){Note("Worm secret not in RAM");return;}
        const auto self=record.Owner;
        if(!Custody.OwnsKey(self)){
            Note("Wormhole owner is not loaded");return;
        }
        Relic::WormMessage next;
        std::copy_n(self.begin(),8,next.SenderPrefix.begin());
        // Same message bar accepts ordinary text and lossless Dex public objects.
        if(!PortalComposeObject){
            if(const auto shared=Relic::DecodeShared(PortalText))
                PortalComposeObject=WormUiEvent{WormUiEvent::Type::Object,shared->Name,
                    shared->Kind,*shared,false};
        }
        const bool object=PortalComposeObject.has_value();
        if(object){
            if(!PortalComposeObject->PublicObject){
                Note("Cannot Feed an artificial preview object");return;
            }
            const auto& item=*PortalComposeObject->PublicObject;
            if(Geometry.Blocked(item.Address)){Note("Inactive Facet");return;}
            next.Kind=Relic::WormKind::Facet;
            next.Payload=item.Wire;
        }else if(!PortalText.empty()){
            next.Kind=Relic::WormKind::Text;
            next.Payload.assign(PortalText.begin(),PortalText.end());
        }else return;
        try {
            auto update=Geometry.Prepare(record.Address,std::move(next));
            Udp->Publish(update.Packet);
            Geometry.Commit(record.Address,std::move(update));
            if(object){PortalComposeObject.reset();}
            SeedWormWindow();
        }catch(const std::exception& e){Note(std::string("Worm not sent: ")+e.what());return;}
        PortalText.clear();PortalTextCursor=0;PortalTyping=true;WormEventFocus=-1;
        Selection=205;
    }


    void Interface::ActivateWormEvent(int index){
        if(!WormPasteReady())return;
        if(const auto event=WormTailAt(index);event && event->PublicObject)ImportSharedObject(*event->PublicObject);
    }


    int Interface::PortalFieldCount() const {
        return static_cast<int>(KnownFields.size());
    }


    std::string Interface::PortalFieldName(int index) const {
        if(index<0||index>=PortalFieldCount())return {};
        if(index<static_cast<int>(KnownFields.size())){
            const auto& address=KnownFields[static_cast<std::size_t>(index)].Address;
            if(Geometry.HasField(address))return Geometry.Describe(address).Name;
            if(const auto* label=Geometry.NameFor(address))return *label;
            return "Field";
        }
        return {};
    }


    std::string Interface::PortalCurrencyName(int index) const {
        if(index<0||index>=PortalFieldCount())return {};
        if(index<static_cast<int>(KnownFields.size())){
            const auto& address=KnownFields[static_cast<std::size_t>(index)].Address;
            if(Geometry.ContinuumPending(address))return {};
            return Geometry.Describe(address).Currency;
        }
        return {};
    }


    std::string Interface::PortalFieldHeld(int index) const {
        if(index<0||index>=PortalFieldCount())return {};
        if(index<static_cast<int>(KnownFields.size())){
            const auto& address=KnownFields[static_cast<std::size_t>(index)].Address;
            if(Geometry.ContinuumPending(address))return "Sync pending";
            return Decimal(Geometry.Describe(address).Held);
        }
        return std::string("--");
    }


    int Interface::PeerRowCount() const {
        return CatalogRoster()?static_cast<int>(RosterRows().size()):static_cast<int>(InviteChoices().size());
    }


    int Interface::WormVisible(int height) const {return std::max(1,height-11);}


    std::optional<Core::Key> Interface::TailAuthor(const Relic::Prism::Tail& tail) const {
        if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence))return q->Sender;
        if(const auto* p=std::get_if<Core::CompactAntiMatter>(&tail.Evidence))return p->Sender;
        // A Worm prefix is a presentation hint only. Do not mute on ambiguity.
        const auto& prefix=std::get<Relic::WormMessage>(tail.Evidence).SenderPrefix;
        std::optional<Core::Key> author;
        for(const auto& [key,name]:Geometry.Named())if(std::equal(prefix.begin(),prefix.end(),key.begin())){
            if(author&&*author!=key)return {};
            author=key;
        }
        return author;
    }

    std::vector<Relic::Prism::Tail> Interface::TailRows() const {
        std::vector<Relic::Prism::Tail> rows;const auto& tails=Geometry.Tails();
        const auto own=Custody.PublicArc();
        const int collection=PortalTailCollection();
        const auto identity=PreviewIdentity();
        for(std::size_t i=0;i<tails.size();++i){
            const auto& tail=tails[i];
            if(collection==1&&!std::holds_alternative<Relic::WormMessage>(tail.Evidence))continue;
            else if(collection==2&&std::holds_alternative<Relic::WormMessage>(tail.Evidence))continue;
            if(collection>=3){
                const auto author=TailAuthor(tail);
                if(!author|| (identity&&*identity!=*author) ||
                    DexGroup(static_cast<int>(Geometry.Classification(*author)))!=CollectionGroup(collection))continue;
            }
            // Aggregate Tails are the inbox, not a ledger of our own actions.
            {
                if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){
                    if(!Custody.OwnsKey(q->Recipient)||Custody.OwnsKey(q->Sender))continue;
                }else if(const auto* proof=std::get_if<Core::CompactAntiMatter>(&tail.Evidence)){
                    if(Custody.OwnsKey(proof->Sender))continue;
                }else if(const auto* message=std::get_if<Relic::WormMessage>(&tail.Evidence)){
                    if(own&&std::equal(message->SenderPrefix.begin(),message->SenderPrefix.end(),own->begin()))continue;
                }
            }
            rows.push_back(tail);
        }
        return rows;
    }
    std::vector<Relic::Prism::Tail> Interface::FieldTailRows(int field) const {
        if(field<0 || field>=static_cast<int>(KnownFields.size()))return {};
        return Geometry.CurrentTails(KnownFields[static_cast<std::size_t>(field)].Address,Custody.IdentityKeys());
    }

    std::string Interface::TailSender(const Core::Key& key) const {
        if(const auto* label=Geometry.NameFor(key);label&&!label->empty())
            return *label;
        if(const auto name=Custody.Name(key);!name.empty())return name;
        return Hex(key).substr(0,12);
    }

    int Interface::ActivityCount() const {return static_cast<int>(TailRows().size());}

    std::vector<int> Interface::FieldActivityIndices(int field) const {

        const auto rows=FieldTailRows(field);
        std::vector<int> indices;
        for(std::size_t i=0;i<rows.size();++i)indices.push_back(static_cast<int>(i));
        return indices;
    }

    // All Tails, or the current Arc-filtered view.
    std::vector<Relic::Prism::Tail> Interface::ManagedTailRows() const {
        if(const auto row=PreviewCatalogRow();row&&row->Key){
            if(row->Group==3)if(int worm=WormRow(*row->Key);worm>0)return WormTailRows(worm);
            if(row->Group==4){const auto at=std::ranges::find(KnownFields,*row->Key,&CreatedField::Address);
                if(at!=KnownFields.end())return FieldTailRows(static_cast<int>(at-KnownFields.begin()));}
        }
        return TailRows();
    }
    std::vector<int> Interface::PortalActivityIndices() const {
        if(!CatalogPreview()&&PortalActiveWorm>=0)return {};
        if(!CatalogPreview()&&PortalActiveField>=0)return FieldActivityIndices(PortalActiveField);
        std::vector<int> indices;
        const int count=CatalogPreview()?static_cast<int>(ManagedTailRows().size()):ActivityCount();
        for(int i=0;i<count;++i)indices.push_back(i);
        return indices;
    }


    static int TailHeight(const Relic::Prism::Tail& tail){
        const auto* message=std::get_if<Relic::WormMessage>(&tail.Evidence);
        if(message&&message->Kind==Relic::WormKind::Scale)return 4;
        if(auto q=std::get_if<Core::Quark>(&tail.Evidence);q&&q->Tail[0]==Core::FacetMarker)return 4;
        return message && message->Kind!=Relic::WormKind::Text && message->Kind!=Relic::WormKind::Binary &&
            Relic::DecodeEvidenceReference(message->Payload)?4:2;
    }
    void Interface::ClampPortalActivity(int height){
        const auto rows=CatalogPreview()?ManagedTailRows():PortalActiveField>=0?FieldTailRows(PortalActiveField):TailRows();
        PortalActivityFocus=std::min(PortalActivityFocus,static_cast<int>(rows.size())-1);
        Window::Fit(static_cast<int>(rows.size()),std::max(1,height-11),PortalActivityScroll,PortalActivityFocus,
            [&](int i){return TailHeight(rows[static_cast<std::size_t>(i)]);});
    }

    bool Interface::PortalEconomicComposer() const {
        return PortalActiveField>=0;
    }


    bool Interface::PortalTrySubmit(){
        if(!PortalActionReady(208))return false;
        if(PortalActiveField<0){Note("Choose a Field first");return false;}
        PortalRecipientError=PortalRecipient.empty();
        PortalAmountError=!ParsePortalMass(PortalAmount).has_value();
        if(PortalRecipientError){Note("Choose a recipient");return false;}
        if(PortalAmountError){Note("Enter at least 1, up to 4,294,967,295");return false;}
        if(PortalActiveField>=static_cast<int>(KnownFields.size())){
            Note("Field is not available");return false;
        }
        const Core::Hash field=KnownFields[static_cast<std::size_t>(PortalActiveField)].Address;
        if(Geometry.Blocked(field) || (PortalRecipientKey && Geometry.Blocked(*PortalRecipientKey))){Note("Inactive Facet");return false;}
        const auto owner=Custody.PublicArc();
        if(!owner || !Custody.CanSign(field,*owner)){
            Note("Configure and bind your signed public identity first");return false;
        }
        if(!PortalRecipientKey){
            Note("Select a real signed recipient, not a sample or typed name");return false;
        }
        if(PortalMemo.size()>Core::InlineTextBytes){Note("Quark message is at most 54 bytes");return false;}
        if(!Udp){Note("Network is unavailable");return false;}
        try {
            const auto amount=*ParsePortalMass(PortalAmount);
            std::string payload=PortalMemo;
            if(PortalComposeObject&&PortalComposeObject->PublicObject){
                const auto& object=*PortalComposeObject->PublicObject;
                if(Geometry.Blocked(object.Address)){Note("Blocked "+Relic::SharedKindName(object.Kind));return false;}
                payload.assign(1,static_cast<char>(Core::FacetMarker));
                payload.append(reinterpret_cast<const char*>(object.Wire.data()),object.Wire.size());
            }
            const Relic::LocalQuarkIntent intent{field,*owner,*PortalRecipientKey,amount,payload,false};
            const auto result=Submit(intent);
            if(result.Result!=Core::Notice::Advanced && result.Result!=Core::Notice::Collapsed){
                Note("Transfer not admitted locally: "+result.Reason);return false;
            }
            PortalComposeObject.reset();PortalAmount.clear();PortalMemo.clear();PortalAmountCursor=PortalMemoCursor=0;
            return true;
        }catch(const std::exception& e){
            Note(std::string("Transfer not completed: ")+e.what());return false;
        }
    }


    std::string Interface::PortalOwnName() const {
        if(const auto key=Custody.PublicArc())return Custody.Name(*key);
        return Settings.MowsieName;
    }


    std::string Interface::PortalHeaderText() const {
        if(PortalActiveField>=0&&PortalActiveField<PortalFieldCount())
            return PortalFieldName(PortalActiveField)+" · "+
                   PortalFieldHeld(PortalActiveField)+" "+
                   PortalCurrencyName(PortalActiveField);
        if(PortalActiveWorm>=0){
            const int index=PortalActiveWorm-1;
            if(index>=0&&index<static_cast<int>(Geometry.Records().size()))
                return Geometry.Records()[static_cast<std::size_t>(index)].Name;

        }
        return "Tails"; // The Child name occupies a separate right-hand header slot.
    }


    std::optional<Core::Key> Interface::WormKey(int row) const {
        if(row<1 || static_cast<std::size_t>(row)>Geometry.WormCount())return {};
        return Geometry.Worms()[row-1];
    }
    int Interface::WormRow(const Core::Key& key) const {
        const auto keys=Geometry.Worms();
        const auto at=std::ranges::find(keys,key);
        return at==keys.end()?-1:static_cast<int>(at-keys.begin())+1;
    }
    std::string Interface::PortalWormClock(int worm) const {
        const auto arc=WormKey(worm);
        const auto* channel=arc?Geometry.ScaleFor(*arc):nullptr;
        const auto seconds=channel?static_cast<int>(channel->Remaining().count()):0;
        char clock[16];std::snprintf(clock,sizeof(clock),"%02d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
        return clock;
    }


    void Interface::ClearPortalDraft(){
        Picker.Open=false;
        ClipboardNotice.clear();
        PortalComposeObject.reset();PortalText.clear();PortalTextCursor=0;PortalTyping=false;
        PortalRecipient.clear();PortalRecipientKey.reset();PortalAmount.clear();PortalMemo.clear();
        PortalMemoCursor=0;PortalAmountCursor=0;
        PortalRecipientError=false;PortalAmountError=false;
        PortalRecipientMode=false;
    }


    void Interface::ReturnPortalToActivity(){SetPortalCollection(0);Selection=204;}


    void Interface::OpenPortalActivity(int index){
        if(PortalActiveField>=0&&!CatalogPreview()){
            if(!CanCompose())return;
            const auto rows=FieldTailRows(PortalActiveField);
            if(index>=0&&index<static_cast<int>(rows.size()))
                if(const auto* q=std::get_if<Core::Quark>(&rows[index].Evidence))
                    if(auto item=Relic::DecodeEvidenceReference(Core::FacetPayload(q->Tail)))ImportSharedObject(*item);
            return;
        }
        const auto rows=CatalogPreview()?ManagedTailRows():TailRows();
        if(index<0||index>=static_cast<int>(rows.size()))return;
        CommitPortalArc(rows[index].Arc,false,true);
    }


    void Interface::ClampWormScroll(int height) {
        if(Selection==203||!CatalogRoster()){PortalTailPreview=0;PortalPreviewKey.reset();}
        const int count=PeerRowCount();
        WormFocus=std::clamp(WormFocus,0,std::max(0,count-1));
        if(CatalogRoster()&&((Selection>=100&&Selection<200)||(Selection>=220&&Selection<=223))){
            const auto row=PreviewCatalogRow();
            PortalTailPreview=PortalTailCollection()+1;const auto key=row?row->Key:std::optional<Core::Key>{};
            if(key!=PortalPreviewKey){PortalPreviewKey=key;PortalActivityFocus=-1;PortalActivityScroll=0;}
        }
        const auto layout=BuildWormListLayout();
        const int room=WormVisible(height);
        if(!layout.Roofs.empty()){
            int first=-1,last=-1;
            if(Selection>=220&&Selection<=223){
                const int group=CatalogRoster()&&!PortalScope?CollectionGroup(Selection-219):0;
                if(group<static_cast<int>(layout.Roofs.size())){
                    first=layout.Roofs[group];
                    last=std::min(layout.Floors[group],first+room-1);
                }
            }else if(count&&Selection>=100&&Selection<200){
                const int group=layout.Groups[WormFocus];
                first=last=layout.Lines[WormFocus];
                if(first==layout.Roofs[group]+2)first-=2;
                if(last+1==layout.Floors[group])++last;
            }
            if(first>=0)WormScroll=List::KeepVisible(WormScroll,first,last,room,layout.TotalLines);
            WormScroll=std::clamp(WormScroll,0,std::max(0,layout.TotalLines-room));
            return;
        }
        // Existing recipient and Scale picker viewport.
        const int visible=WormVisible(height);
        if(!count){WormScroll=0;return;}
        if(Selection==201||Selection==202||Selection==208){
            WormScroll=std::clamp(WormScroll,0,std::max(0,layout.TotalLines-visible));return;
        }
        const int line=layout.Lines[WormFocus];
        WormScroll=List::KeepVisible(WormScroll,line,line,visible,layout.TotalLines);
    }


    void Interface::SetPortalCollection(int choice) {
        // A collection change is a return to the user's own Tails.
        // It dismisses a selected Field, Wormhole, recipient and draft.
        // Changing MAIN pages (Portal / Relic / Fields) does not call this,
        // so the context survives navigation between those pages.
        HeaderFlashSelection=0;
        ClearPortalDraft();
        PortalActiveField=-1;PortalActiveWorm=-1;
        PortalWormNaming=false;PortalWormPicking=false;
        PortalComposeObject.reset();
        WormEventFocus=-1;WormEventScroll=0;

        PortalRecipientMode=false;
        PortalActivityFocus=-1;PortalActivityScroll=0;
        Message.clear();MessageUntil=Clock::time_point::min();
        PortalCollection=std::clamp(choice,0,4);PortalScope=0;MeritMode=false;PortalPreviewKey.reset();PortalIdentity.reset();
        PortalMouseTail=0;PortalTailPreview=0;


        WormFocus=0;WormScroll=0;

        Selection=203;
    }


    bool Interface::ClipboardCopy(const Relic::SharedObject& item){
        const auto text=Relic::EncodeShared(item);
        if(!Clipboard::CopyPublic(text)){ClipboardFeedback("Clipboard unavailable");return false;}
        CopiedSharedText=text;
        ClipboardNotice.clear();
        return true;
    }

    void Interface::ClipboardFeedback(std::string message){
        ClipboardNotice=std::move(message);
        ClipboardNoticeUntil=Clock::now()+Flux<5>;
    }

    void Interface::PastePortalInput(){
        if(!PortalActionReady(212))return;
        auto text=Clipboard::Paste();
        if(!text && !Clipboard::Desktop() && !CopiedSharedText.empty()){
            InsertPortalPaste(CopiedSharedText);
            ClipboardFeedback("Using local copy");
        }else if(!text)ClipboardFeedback("Use terminal Paste (Ctrl+Shift+V)");
        else InsertPortalPaste(std::move(*text));
    }

    void Interface::InsertPortalPaste(std::string text){
        if(PortalWormNaming || !PortalActionReady(212))return;
        while(!text.empty() && (text.back()=='\r'||text.back()=='\n'))text.pop_back();
        if(text.empty()){ClipboardFeedback("Clipboard is empty");return;}
        for(auto& c:text)if(c=='\r'||c=='\n'||c=='\t')c=' ';
        if(!Core::ValidUtf8(text)||std::ranges::any_of(text,[](unsigned char c){return c<32||c==127;})){
            ClipboardFeedback("Paste requires plain text");return;
        }
        const bool economic=PortalEconomicComposer();
        auto& draft=economic?PortalMemo:PortalText;
        auto& cursor=economic?PortalMemoCursor:PortalTextCursor;
        if(const auto object=Relic::DecodeShared(text)){
            PortalComposeObject=WormUiEvent{WormUiEvent::Type::Object,object->Name,
                object->Kind,*object,false};
            draft.clear();cursor=0;
        }else{
            const auto limit=economic?Core::InlineTextBytes:512u;
            if(!Runes{draft,cursor}.Insert(text,limit)){
                ClipboardFeedback("Paste exceeds "+std::to_string(limit)+" bytes");return;
            }
            PortalComposeObject.reset();
        }
        ClipboardNotice.clear();
        if(PortalCollection==1){PortalWormPicking=false;PositionPortalContext();}
        PortalTyping=true;Selection=205;InPage=true;
    }

    void Interface::SubmitPortalInput(){
        if(!PortalActionReady(205))return;
        if(PortalCollection==1){SubmitWormLocal();return;}
        if(PortalCollection!=0||PortalRecipientMode)return;
        const auto item=PortalComposeObject?PortalComposeObject->PublicObject:Relic::DecodeShared(PortalText);
        if(!item){if(!PortalText.empty())Note("Expected Mowsie or Field");return;}
        if(ImportSharedObject(*item)){
            Note("Added to Prism");PortalComposeObject.reset();PortalText.clear();PortalTextCursor=0;
        }
    }

    bool Interface::ImportSharedObject(const Relic::SharedObject& item){
        if(Geometry.Blocked(item.Address)){Note("Blocked Facet");return false;}
        if(!Follow(item)){Note("Prism rejected an invalid Facet");return false;}
        if(Geometry.HasField(item.Address))ShowRememberedField(item.Address);
        Note("Facet retained in Prism; request projected: "+item.Name);
        return true;
    }


    void Interface::ToggleDexPeer() {
        if(!MeritMode||PortalRecipientMode)return;
        const auto rows=RosterRows();
        if(WormFocus<0||WormFocus>=static_cast<int>(rows.size()))return;
        const auto& row=rows[static_cast<std::size_t>(WormFocus)];
        const auto key=row.Object?std::optional<Core::Key>(row.Object->Address):row.Key;
        if(key && !Custody.OwnsKey(*key)){
            const auto state=Geometry.State(*key);
            try{SetFacetInterest(*key,static_cast<Relic::Mode>((int(state)+1)%3),row.Name);}
            catch(const std::exception& e){Note(e.what());return;}
            if(row.Group==3)SeedWormWindow();
            RefreshFieldRows();
            const auto updated=RosterRows();
            const auto it=std::find_if(updated.begin(),updated.end(),[&](const auto& r){return r.Key==key;});
            if(it!=updated.end()){WormFocus=static_cast<int>(it-updated.begin());Selection=100+WormFocus;}
        }else return;
        Note("Facet preference updated");
    }

void Interface::RenderPortal(Canvas& c) {
    using T=Canvas::Tone;

            // 41.81.34 Portal: fixed-width left roster, expandable right workspace.
            // The right-hand Home bar always retains its full width.
            // Anchor the left collection to its original 80x24 footprint.
            // Only its height grows. Extra terminal columns belong entirely
            // to the right-hand context, activity display, and Home input.
            // The centered top navigation roof is deliberately independent.
            constexpr int left=1, right=24, workLeft=25;
            const int footer=c.Height;
            const int midBottom=footer-3;
            const auto border=T::HeaderBorder; // outer Portal frames: primary border
            const auto outline=[&](int x1,int x2,int top,int bottom,T tone){
                if(x2-x1<2||bottom-top<2)return;
                c.Put(top,x1,"╭"+Canvas::Repeat("─",x2-x1-1)+"╮",tone);
                for(int y=top+1;y<bottom;++y){c.Put(y,x1,"│",tone);c.Put(y,x2,"│",tone);}
                c.Put(bottom,x1,"╰"+Canvas::Repeat("─",x2-x1-1)+"╯",tone);
            };
            // Shared ten-slot semantic vocabulary (also used by Relic / Fields).
            const int listBottom=footer-3;
            ClampWormScroll(c.Height);
            Window::Button(c,4,left,right-left+1,RootAligned()?"Merit":"Align",InPage&&Selection==206,Palette::Secondary);
            c.Target(left,4,right,6,206,true);
            outline(left,right,7,listBottom,InPage&&(Selection==203||Selection==219||(Selection>=100&&Selection<200)||(Selection>=220&&Selection<=223))?T::Primary:border);
            c.Target(left,7,right,listBottom,203,false);
            // A single list renderer owns the category borders, clipping,
            // focus marks, disabled rows, and identity hues for ALL rosters.
            std::vector<List::Row> entries;
            std::vector<List::Section> sections;
                        if(CatalogRoster()){
                sections=PortalScope?ExpandedSections(PortalScope):DexSections();
                if(PortalScope)sections.front().Active=!CommittedArc();
                const auto arc=CommittedArc();
                for(const auto& row:RosterRows()){
                    const bool own=row.Key&&Custody.OwnsKey(*row.Key);
                    const bool active=!MeritMode&&arc&&row.Key==arc;
                    entries.push_back({row.Name,PortalScope?0:DexGroup(row.Group),
                        row.Blocked,MeritMode,InPage&&Selection==100+static_cast<int>(entries.size()),
                        row.Transient,own,active});
                    if(row.Group==2&&row.Key)entries.back().ScribeHue=row.Key->front();
                }
            }else{
                sections={{"Mowsies"},{"Scribes"}};
                for(const auto& peer:InviteChoices()){
                    const bool transient=peer.Recipient&&Geometry.State(*peer.Recipient)==Relic::Mode::Transient;
                    entries.push_back({peer.Name,peer.IsCore?1:0,peer.Blocked,false,
                        InPage&&Selection==100+static_cast<int>(entries.size()),transient,peer.IsOwn});
                    if(peer.IsCore&&peer.Recipient)entries.back().ScribeHue=peer.Recipient->front();
                }
            }
            List::Draw(c,entries,sections,8,listBottom-1,WormScroll,100,InPage?Selection:0);
            const int actionId=PortalLeftAction();
            const bool enabled=PortalActionReady(actionId);
            const std::string label=SpawnAction()?"Spawn":actionId==201?"Scale":actionId==209?"Copy":PortalRecipient.empty()?"Send":PortalRecipient;
            Window::Button(c,footer-2,left,right-left+1,label,
                InPage&&(Selection==actionId||PortalWormPicking||PortalRecipientMode||PortalWormNaming),
                !enabled?Palette::SecondaryInactive:PortalRecipientError&&actionId==208?Palette::Warning:Palette::Secondary,
                actionId!=209||SpawnAction()||(HeaderFlashSelection==209&&Clock::now()<HeaderFlashUntil));
            if(!enabled&&InPage&&Selection==actionId)c.PutBold(footer-1,left+(right-left+1-Window::Cells(label))/2,label,Palette::SecondaryInactive);
            c.Target(left,footer-2,right,footer,actionId,true);
            const bool alias=PortalActionReady(210);
            const bool titlePreview=PortalTitlePreview();
            const bool fieldAction=PortalCollection==2&&PortalActiveField>=0&&!titlePreview;
            const int actionLeft=c.Width-8;
            const auto visibleRow=PreviewCatalogRow();
            const auto visibleArc=visibleRow?visibleRow->Key:CatalogPreview()?std::nullopt:CommittedArc();
            const bool muted=visibleArc&&Geometry.Blocked(*visibleArc);
            const int headerEnd=alias||fieldAction?actionLeft-1:c.Width;
            const int nameX=workLeft+2;
            int previewField=-1,previewWorm=-1;
            // Catalog selection previews a known workspace without committing it.
            if(visibleRow&&visibleRow->Key){
                if(visibleRow->Group==3)previewWorm=WormRow(*visibleRow->Key);
                else if(visibleRow->Group==4){for(int i=0;i<PortalFieldCount();++i)if(KnownFields[i].Address==*visibleRow->Key){previewField=i;break;}}
            }
            const bool catalogPreview=CatalogPreview();
            const int shownField=catalogPreview?previewField:previewField>=0?previewField:PortalActiveField;
            const int shownWorm=catalogPreview?previewWorm:previewWorm>=0?previewWorm:PortalActiveWorm;
            const bool wormHeader=shownWorm>=0;
            outline(workLeft,headerEnd,4,6,Selection==204&&InPage?T::Primary:border);
            const auto headerAction=[&](int id,int x1,int x2,std::string_view caption){
                const bool ready=PortalActionReady(id),focused=ready&&InPage&&Selection==id;
                const bool flash=focused&&(id==210?NameEditing:HeaderFlashSelection==id&&Clock::now()<HeaderFlashUntil);
                outline(x1,x2,4,6,focused?T::Primary:border);
                c.PutBold(5,x1+(x2-x1+1-Window::Cells(caption))/2,caption,!ready?Palette::SecondaryInactive:flash?Palette::Focus:Palette::Secondary);
                if(ready)c.Target(x1,4,x2,6,id,true);
            };
            if(alias||fieldAction)headerAction(alias?210:215,actionLeft,c.Width,alias?"Alias":"Purge");
            c.Target(workLeft,4,headerEnd,6,204,true);
            if(NameEditing){
                c.PutBold(5,nameX,StageName,Palette::Primary);
                c.PutCursor(5,nameX,StageName,NameCursor);
                c.Editor(5,nameX-1,headerEnd-1,204,nameX,StageName);
            }else{
                const auto owner=ClipCells(PortalOwnName(),16);
                std::string context=shownField>=0?PortalFieldName(shownField):wormHeader?
                    (previewWorm>0?Geometry.Records()[static_cast<std::size_t>(previewWorm-1)].Name:PortalHeaderText()):
                    std::string(TailNames[PortalTailCollection()]);
                if(const auto identity=PreviewIdentity())context=Possessive(TailSender(*identity));
                if(MeritMode)context="Merit";
                const auto heading=Window::FitHeading(owner,context,
                    !MeritMode&&shownField>=0?PortalFieldHeld(shownField):!MeritMode&&shownWorm>0?PortalWormClock(shownWorm):"",
                    !MeritMode&&shownField>=0?PortalCurrencyName(shownField):"",headerEnd-nameX-1);
                const int primary=muted?Palette::PrimaryInactive:Palette::Primary;
                const int secondary=muted?Palette::SecondaryInactive:Palette::Secondary;
                int contextX=nameX;
                if(!heading.Owner.empty()){
                    c.PutBold(5,nameX,heading.Owner,primary);
                    const int arrowX=nameX+Window::Cells(heading.Owner)+1;
                    c.PutBold(5,arrowX,"→",secondary);contextX=arrowX+2;
                }
                c.PutBold(5,contextX,heading.Context,!MeritMode&&titlePreview?secondary:primary);
                if(!heading.Value.empty())c.PutBold(5,headerEnd-1-Window::Cells(heading.Value),heading.Value,secondary);

            }
            // Replace only the Tails viewport, including its hit targets.
            const bool charms=CanCharm();
            if(!charms||!InPage||(Selection!=205&&Selection!=207&&Selection!=Charms::Toggle))Picker.Open=false;
            if(!charms&&Selection==Charms::Toggle)Selection=204;
            if(Picker.Open){
                outline(workLeft,c.Width,7,midBottom,Picker.Focused?T::Primary:border);
                DrawCharms(c,workLeft+1,8,c.Width-1,midBottom-1);
            }else{
                const bool activity=(shownField<0&&shownWorm<0);
                outline(workLeft,c.Width,7,midBottom,
                        InPage&&(Selection==211||(Selection>=3000&&Selection<5000))?T::Primary:border);
                c.Target(workLeft,7,c.Width,midBottom,211,true);

                const auto rows=activity?TailRows():shownField>=0?FieldTailRows(shownField):WormTailRows(shownWorm);
                const bool preview=catalogPreview||previewWorm>=0||previewField>=0;
                const int base=wormHeader&&!preview?4000:3000;
                int& scroll=base==4000?WormEventScroll:PortalActivityScroll;
                int& focus=base==4000?WormEventFocus:PortalActivityFocus;
                focus=std::clamp(focus,-1,static_cast<int>(rows.size())-1);
                const auto height=[&](int i){return TailHeight(rows[static_cast<std::size_t>(i)]);};
                const bool purgeNotice=shownField>=0&&PurgeNotice&&KnownFields[shownField].Address==PurgeNotice->Field;
                if(purgeNotice&&!PurgeNotice->Actual&&Custody.PublicArc()&&Geometry.HasField(PurgeNotice->Field)&&!Geometry.AwaitingReplacement(PurgeNotice->Field)){
                    const auto* q=Geometry.Personal(PurgeNotice->Field,*Custody.PublicArc()).Latest();
                    if(q&&q->IsRoot()&&q->Cusp>=PurgeNotice->Minimum)PurgeNotice->Actual=q->Cusp;
                }
                const int tailEnd=midBottom-(purgeNotice?2:0);
                const auto view=Window::Fit(static_cast<int>(rows.size()),tailEnd-8,scroll,!InPage||Selection<base||Selection>=base+1000?-1:focus,height,
                    PortalMouseTail==Selection&&PortalMouseTail!=0?&PortalTailViewport:nullptr);
                PortalTailViewport=view;
                int y=tailEnd-view.Rows-view.Skip;
                const auto records=Geometry.Records();
                for(int i=view.First;i<view.Last;++i){
                    const auto& tail=rows[static_cast<std::size_t>(i)];
                    Window::Entry entry;
                    const auto author=TailAuthor(tail);
                    entry.Muted=Geometry.Blocked(tail.Arc)||(author&&Geometry.Blocked(*author));
                    if(Geometry.HasField(tail.Arc))entry.Source=Geometry.Describe(tail.Arc).Name;
                    else if(const auto record=std::ranges::find(records,tail.Arc,&WormRecord::Address);record!=records.end())entry.Source=record->Name;
                    else if(const auto* name=Geometry.NameFor(tail.Arc))entry.Source=*name;
                    if(entry.Source.empty())entry.Source=Hex(tail.Arc).substr(0,12);
                    if(!activity)entry.Source.clear();
                    if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){
                        const bool incoming=Custody.OwnsKey(q->Recipient)&&!Custody.OwnsKey(q->Sender);
                        entry.Sender=TailSender(q->Sender);entry.Own=Custody.OwnsKey(q->Sender);
                        if(shownField>=0 && entry.Own && q->Recipient!=q->Sender)
                            entry.Recipient=TailSender(q->Recipient);
                        if(auto item=Relic::DecodeEvidenceReference(Core::FacetPayload(q->Tail))){
                            entry.Body=item->Name;entry.Type=Relic::SharedKindName(item->Kind);entry.Added=KnownShared(*item);
                            entry.Muted|=Geometry.Blocked(item->Address);
                        }else entry.Body=Core::ExtractInlineText(q->Tail).value_or(std::string{});
                        const auto currency=Geometry.HasField(q->FieldAddress)?Geometry.Describe(q->FieldAddress).Currency:std::string("Salt");
                        entry.Value=std::string(q->Sender==q->Recipient?"Self ":incoming?"+ ":"- ")+Decimal(q->Salt)+" "+currency;
                    }else if(const auto* proof=std::get_if<Core::CompactAntiMatter>(&tail.Evidence)){
                        entry.Sender=TailSender(proof->Sender);entry.Own=Custody.OwnsKey(proof->Sender);
                        entry.Body=entry.Own?"You are an asshole.":entry.Sender+" is an asshole.";
                    }else{
                        const auto event=WormTailView(tail.Arc,std::get<Relic::WormMessage>(tail.Evidence));
                        entry.Sender=event.Sender;entry.Own=event.Own;entry.Body=event.Label;
                        if(event.PublicObject)entry.Muted|=Geometry.Blocked(event.PublicObject->Address);
                        if(event.Kind==WormUiEvent::Type::Invite){entry.Type="Scale";entry.Added=true;}
                        if(event.Kind==WormUiEvent::Type::Object){entry.Type=Relic::SharedKindName(event.ObjectKind);entry.Added=event.Added;}
                    }
                    c.Target(workLeft+1,std::max(8,y),c.Width-1,std::min(tailEnd-1,y+height(i)-1),base+i,true);
                    Window::Tail(c,y,workLeft,c.Width,8,tailEnd-1,entry,Selection==base+i);
                    y+=height(i);
                }
                if(purgeNotice){
                    Window::Entry notice;
                    notice.Sender=PurgeNotice->Actual?"Continuum Released":"Reacquisition Pending";
                    notice.Body="Reacquisition "+Decimal(PurgeNotice->Actual.value_or(PurgeNotice->Minimum))+" of 65,535";
                    notice.Own=true;
                    Window::Tail(c,tailEnd,workLeft,c.Width,8,midBottom-1,notice,false);
                }
            }
            // Recipient is the fixed left slot above. The middle Message
            // input expands with terminal width. The rightmost amount button
            // is ALWAYS 18 columns (including its border), even at 160x48.
            const int homeLeft=workLeft;
            const bool economic=PortalEconomicComposer();
            const int amountLeft=c.Width-17; // 18 terminal cells, inclusive
            const int homeRight=(economic?amountLeft-1:c.Width)-(charms?Charms::ButtonWidth:0);
            outline(homeLeft,homeRight,footer-2,footer,Selection==205&&!(Picker.Open&&Picker.Focused)?T::Primary:border);
            const bool composerReady=PortalActionReady(205);
            const bool spawnComposer=SpawnAction();
            const bool naming=spawnComposer&&PortalWormNaming;
            if(CanCompose())c.Target(homeLeft,footer-2,homeRight,footer,205,true);
            const int inputX=homeLeft+4;
            const int inputWidth=std::max(0,homeRight-inputX-1);
            const bool paste=PortalActionReady(212);
            const bool editing=InPage&&Selection==205&&PortalTyping;
            const auto& text=economic?PortalMemo:PortalText;
            const auto cursor=economic?PortalMemoCursor:PortalTextCursor;
            if(charms){
                const bool selected=InPage&&(Selection==Charms::Toggle||(Picker.Open&&Picker.Focused));
                Window::Button(c,footer-2,homeRight+1,Charms::ButtonWidth,Charms::Icon,selected,Palette::Secondary);
                c.Target(homeRight+1,footer-2,homeRight+Charms::ButtonWidth,footer,Charms::Toggle);
            }
            c.PutBold(footer-1,homeLeft+2,"+",InPage&&Selection==212?Palette::Focus:paste?Palette::Primary:Palette::PrimaryInactive);
            if(paste)c.Target(homeLeft+1,footer-1,homeLeft+3,footer-1,212,true);
            if(!ClipboardNotice.empty() && Clock::now()<ClipboardNoticeUntil){
                c.PutSlot(footer-1,inputX,ClipCells(ClipboardNotice,inputWidth),Palette::Secondary);
            }else if(spawnComposer){
                if(naming)Window::FacetLine(c,footer-1,homeLeft,homeRight,PortalWormTitle,false,false,false);
                else c.PutSlot(footer-1,inputX,"…",Palette::PrimaryInactive);
                c.PutSlot(footer-1,homeRight-6,"Scale",Palette::PrimaryInactive);
                c.PutBold(footer-1,homeLeft+2,"+",paste?Palette::Primary:Palette::PrimaryInactive);
                if(naming){
                    if(editing)c.PutCursor(footer-1,inputX,PortalWormTitle,PortalWormCursor);
                    c.Editor(footer-1,inputX-1,homeRight-7,205,inputX,PortalWormTitle);
                }
            }else if(PortalComposeObject){
                Window::FacetLine(c,footer-1,homeLeft,homeRight,PortalComposeObject->Label,false,!composerReady,editing&&composerReady,Relic::SharedKindName(PortalComposeObject->ObjectKind));
                // The composer plus is a paste control, not a status marker.
                c.PutBold(footer-1,homeLeft+2,"+",paste?Palette::Primary:Palette::PrimaryInactive);
            }else if(text.empty()){
                if(editing)c.PutCursor(footer-1,inputX);
                else c.PutSlot(footer-1,inputX,"…",Palette::PrimaryInactive);
            }else if(inputWidth>2){
                const auto slice=Runes::ClipCaret(text,cursor,inputWidth,PortalMouseStart);
                const int x=inputX+int(slice.Left);
                if(slice.Left)c.PutSlot(footer-1,inputX,"…",Palette::PrimaryInactive);
                c.PutSlot(footer-1,x,slice.Text,composerReady?Palette::Secondary:Palette::SecondaryInactive);
                if(slice.Right)c.PutSlot(footer-1,inputX+inputWidth-1,"…",Palette::PrimaryInactive);
                if(editing)c.PutCursor(footer-1,x,slice.Text,slice.Cursor);
                if(CanCompose()){
                    const auto start=std::min(cursor,text.size())-slice.Cursor;
                    c.Editor(footer-1,inputX-1,homeRight-1,205,x,slice.Text,false,start);
                    if(slice.Right){
                        const int more=inputX+inputWidth-1;
                        c.Editor(footer-1,more,homeRight-1,205,more,{},false,
                                 Runes::Next(text,start+slice.Text.size()));
                    }
                }
            }
            if(economic){
                outline(amountLeft,c.Width,footer-2,footer,Selection==207&&InPage?T::Primary:border);
                if(CanCompose())c.Target(amountLeft,footer-2,c.Width,footer,207,true);
                // Empty Amount behaves like Message: the muted hint disappears
                // immediately on focus, while entered digits remain secondary.
                const bool amountHint=PortalAmount.empty()&&!(InPage&&Selection==207);
                const std::string amountLabel=amountHint?"Salt":
                    PortalGroupedMass(PortalAmount);
                const int interior=std::max(0,c.Width-amountLeft-1);
                const auto shown=ClipCells(amountLabel,interior);
                // Type Amount and the digits stay centered inside
                // the stable 18-cell amount control.
                const int amountX=amountLeft+1+
                    (interior-static_cast<int>(shown.size()))/2;
                if(PortalAmountError)c.PutSlot(footer-1,amountX,shown,Palette::Warning);
                else if(amountHint)c.PutBold(footer-1,amountX,shown,PortalActionReady(207)?Palette::Secondary:Palette::SecondaryInactive);
                else c.PutSlot(footer-1,amountX,shown,PortalActionReady(207)?Palette::Secondary:Palette::SecondaryInactive);
                if(Selection==207&&InPage)c.PutCursor(footer-1,amountX,shown,PortalAmountCursor,true);
                if(CanCompose()&&!amountHint)c.Editor(footer-1,amountLeft+1,c.Width-1,207,amountX,shown,true);
            }

}

// Tab moves between compartments; arrows traverse their contents.
void Interface::NavigatePortalTab(bool backwards) {
    PortalMouseTail=0;
    const int current=InPage?Selection:0;
    const int action=PortalLeftAction();
    std::vector<int> stops{0,206,203,action,204};
    if(PortalActionReady(210))stops.push_back(210);
    else if(PortalActionReady(215))stops.push_back(215);
    stops.push_back(211);
    if(PortalActionReady(205))stops.push_back(205);
    if(CanCharm())stops.push_back(Charms::Toggle);
    const int region=(current>=100&&current<200)||(current>=219&&current<=223)?203:
        current>=3000&&current<5000?211:current==207||current==212?205:current;
    const auto it=std::ranges::find(stops,region);
    const int index=it==stops.end()?0:static_cast<int>(it-stops.begin());
    const int n=static_cast<int>(stops.size());
    Selection=stops[(index+n+(backwards?-1:1))%n];
    InPage=Selection!=0;PortalTyping=Selection==205;
    if(PortalTyping){PortalMemoCursor=PortalMemo.size();PortalTextCursor=PortalText.size();}
}

void Interface::NavigatePortalVertical(bool down) {
            PortalMouseTail=0;
            // Guard a stray top-tab selection, too: never fall through to
            // the bottom composer from Portal's upper boundary.
            if(Selection==0){
                if(down)Selection=204;
                else InPage=false;
                return;
            }
            const int count=PeerRowCount();
            const int bottomLeft=PortalLeftAction();
            const auto activityItems=PortalActivityIndices();
            const int activityCount=static_cast<int>(activityItems.size());
            if(Selection==206){if(down){
                if(PortalPreviewKey){Selection=100+WormFocus;}
                else if(PortalTailPreview>1)Selection=218+PortalTailPreview;
                else Selection=203;
                ClampWormScroll(CurrentTerminalHeight);
            }return;}
            if(Selection==203&&!down){Selection=206;return;}
            if(Selection==bottomLeft&&down)return;
            if(CatalogRoster()){
                if((Selection==203||Selection==219)&&down){Selection=CatalogStops().front();ClampWormScroll(CurrentTerminalHeight);return;}
                if(Selection==219){Selection=203;return;}
                if(Selection==bottomLeft&&Selection!=203&&!down){const auto stops=CatalogStops();Selection=stops.back();if(Selection>=100&&Selection<200)WormFocus=Selection-100;ClampWormScroll(CurrentTerminalHeight);return;}
                if((Selection>=100&&Selection<200)||(Selection>=220&&Selection<=223)){
                    const auto stops=CatalogStops();const auto at=std::ranges::find(stops,Selection);
                    const int next=static_cast<int>(at-stops.begin())+(down?1:-1);
                    Selection=next<0?206:next>=static_cast<int>(stops.size())?bottomLeft:stops[next];
                    if(Selection>=100&&Selection<200)WormFocus=Selection-100;
                    ClampWormScroll(CurrentTerminalHeight);return;
                }
            }
            if(Selection==219){Selection=down?bottomLeft:203;return;}
            // Scrolling enters the Tail list directly. Tab may still select its boundary.
            const auto enterTails=[&](bool remember){
                Selection=211;PortalTyping=false;
                if(remember&&PortalActiveWorm>=0&&!CatalogPreview()&&WormEventFocus>=0&&
                   WormEventFocus<static_cast<int>(WormTailRows(PortalActiveWorm).size()))Selection=4000+WormEventFocus;
                else if(remember&&(PortalActiveWorm<0||CatalogPreview())&&PortalActivityFocus>=0&&
                        PortalActivityFocus<activityCount)Selection=3000+PortalActivityFocus;
                else Enter();
            };
            const auto tailBottom=[&]{
                if(PortalActionReady(205)){Selection=205;PortalTyping=true;}
            };
            if(Selection==205||Selection==207||Selection==212){
                if(down){Selection=205;PortalTyping=true;}
                else {enterTails(false);if(Selection==211)Selection=204;}
                return;
            }
            if(Selection==211){
                if(down){enterTails(true);if(Selection==211)tailBottom();}
                else Selection=204;
                return;
            }
            if(Selection>=4000&&Selection<5000){
                if(down){
                    if(WormEventFocus>=static_cast<int>(WormTailRows(PortalActiveWorm).size())-1){
                        tailBottom();return;
                    }
                    ++WormEventFocus;
                }else{
                    if(WormEventFocus<=0){Selection=204;return;}
                    --WormEventFocus;
                }
                Selection=4000+WormEventFocus;return;
            }
            if(Selection==201||Selection==202||Selection==208||Selection==209){
                // The left footer is the bottom of this roster. Up returns to
                // its rows; Down stays put, including on Dex Copy.
                if(!down){
                    if(count){
                        // Enter a roster from its lower boundary, not its active context.
                        const int initial=count-1;
                        int next=SelectablePortalRow(initial,-1);
                        if(next<0)next=SelectablePortalRow(initial,1);
                        if(next>=0){
                            WormFocus=next;Selection=100+WormFocus;
                            ClampWormScroll(CurrentTerminalHeight);
                        }else Selection=203;
                    }else Selection=203;
                }
                return;
            }
            if(Selection==203){
                // The collection heading is the upper boundary of its roster.
                // Tab or mouse may still deliberately switch main pages.
                if(!down)return;
                if(down&&count){
                    // Enter from the top regardless of the committed context.
                    int next=SelectablePortalRow(0,1);
                    if(next>=0){
                        WormFocus=next;Selection=100+WormFocus;
                        ClampWormScroll(CurrentTerminalHeight);
                    }else Selection=bottomLeft;
                }else Selection=bottomLeft;
                return;
            }
            if(Selection==204||Selection==206||Selection==210||Selection==215){
                if(down){enterTails(true);if(Selection==211)tailBottom();}
                else{InPage=false;Selection=0;}
                return;
            }
            if(Selection>=3000&&Selection<4000){
                if(!activityCount){Selection=204;PortalTyping=false;return;}
                const auto found=std::find(activityItems.begin(),activityItems.end(),Selection-3000);
                const int at=found==activityItems.end()?0:
                    static_cast<int>(found-activityItems.begin());
                if(down){
                    if(at>=activityCount-1){
                        tailBottom();return;
                    }
                    PortalActivityFocus=activityItems[static_cast<std::size_t>(at+1)];
                }else{
                    if(at<=0){Selection=204;return;}
                    PortalActivityFocus=activityItems[static_cast<std::size_t>(at-1)];
                }
                Selection=3000+PortalActivityFocus;
                if(PortalActiveField<0)ClampPortalActivity(CurrentTerminalHeight);
                return;
            }
            if(Selection>=100&&Selection<200){
                if(!count){Selection=203;return;}
                const int next=SelectablePortalRow(WormFocus+(down?1:-1),down?1:-1);
                if(next<0){
                    if(down){
                        // Blocked Scribes are last and cannot receive focus.
                        // Expose their trailing rows on the action instead
                        // of making them reachable or hiding them forever.
                        if(WormPicker()||PortalRecipientMode){
                            const auto layout=BuildWormListLayout();
                            WormScroll=std::max(0,layout.TotalLines-
                                WormVisible(CurrentTerminalHeight));
                        }
                        // Navigation only focuses Open; Enter opens the picker.
                        Selection=bottomLeft;
                    }else Selection=PortalCollection>0&&!PortalRecipientMode&&!WormPicker()?219+PortalCollection:203;
                    ClampWormScroll(CurrentTerminalHeight);return;
                }
                WormFocus=next;Selection=100+WormFocus;
                ClampWormScroll(CurrentTerminalHeight);
                return;
            }
            Selection=PortalActionReady(205)?205:211;PortalTyping=Selection==205;
            PortalMemoCursor=PortalMemo.size();PortalTextCursor=PortalText.size();

}

void Interface::NavigatePortalHorizontal(bool right) {
            PortalMouseTail=0;
            if((Selection==203||Selection==206)&&!right)return;
            if(CatalogRoster()&&right&&((Selection>=100&&Selection<200)||(Selection>=220&&Selection<=223)||Selection==203)){
                ClampWormScroll(CurrentTerminalHeight);Selection=204;return;
            }
            if(CatalogRoster()&&!right&&(Selection==211||(Selection>=3000&&Selection<5000))){
                Selection=PortalPreviewKey||CommittedArc()?100+WormFocus:PortalScope?219+PortalScope:203;return;
            }
            const int action=PortalActionReady(215)?215:210;
            const bool actionReady=PortalActionReady(action);
            if(Selection==205){
                if(right){Selection=PortalEconomicComposer()&&PortalActionReady(207)?207:205;
                    if(Selection==207)PortalAmountCursor=PortalAmount.size();}
                else Selection=PortalActionReady(212)?212:PortalLeftAction();
            }
            else if(Selection==207&&!right){
                if(PortalAmountCursor>0)--PortalAmountCursor;
                else{Selection=205;PortalTyping=PortalEconomicComposer();
                    PortalMemoCursor=PortalMemo.size();}
            }
            else if(Selection==212)Selection=right?205:PortalLeftAction();
            else if(Selection==201||Selection==208||Selection==209){if(right)Selection=PortalActionReady(212)?212:PortalActionReady(205)?205:204;}
            else if(Selection==203&&right)Selection=204;
            else if(Selection==204)Selection=right?(actionReady?action:PortalActionReady(205)?205:204):203;
            else if(Selection==210||Selection==215)Selection=right?(PortalActionReady(205)?205:211):204;
            else if(Selection==206&&right)Selection=204;
            // Lists and activity objects are keyboard islands. Left/Right
            // never change columns from a row: only headers, actions, and
            // editors provide deliberate horizontal transitions. This also
            // prevents accidentally leaving Wormhole Food, PrivateScales or Recipients.
            else if(Selection>=100&&Selection<200)return;
            else if(Selection>=3000&&Selection<5000)return;
            PortalTyping=Selection==205;
            if(Selection==205){
                PortalMemoCursor=PortalMemo.size();
                PortalTextCursor=PortalText.size();
            }
            return;

}

} // namespace Mowsie
