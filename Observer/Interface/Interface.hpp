#pragma once
#include "Observer/Lens/Shared.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include "Relic/Inlay/Attune/Attune.hpp"
#include "Observer/Lens/Window/Window.hpp"
#include "Observer/Lens/Charms/Charms.hpp"
#include "Observer/Crumb/Crumb.hpp"

namespace Mowsie {
struct Session;
struct Interface : Relic::Attune {
    Config Settings;
    int Tab=0,Selection=0;
    bool InPage=false,Seek=false,Running=true;
    bool DetachRequested=false;
    std::shared_ptr<TitleMenu> TitleScreen;
    void FinishTitle(TitleResult result);
    std::string Message,Pending;
    bool NameEditing=false;
    bool ImportSharedObject(const Relic::SharedObject& item);
    bool KnownShared(const Relic::SharedObject& item) const;
    std::vector<Relic::Prism::Tail> TailRows() const;
    std::vector<Relic::Prism::Tail> FieldTailRows(int field) const;
    std::string TailSender(const Core::Key& key) const;
    std::uint16_t Listen;
    std::string Bind;
    bool ColorsEditing=false;
    Theme StageTheme;
    int ColorFocus=0;
    std::string StageName;
    std::size_t NameCursor=0;
    Time LastSample{};
    int RequestedFPS=0; // Optional external display-rate cap, not a poll interval.
    std::uint64_t LastCpuAll=0,LastCpuIdle=0;
    double CpuLoad=0,CpuTarget=0;
    struct Meter {double Rx=0,Tx=0;};
    Meter TotalMeter,OriginMeter,DisplayedRates;
    double HeaderScale=1024.0;
    std::map<Core::Key,Meter> ScribeMeters;
    Clock::time_point LastMeter=Clock::time_point::min();
    void SmoothMeters(Clock::time_point now);
    std::deque<double> CpuTrace; // percent history

    int ShellScroll=0,ShellFlashSelection=0;
    Clock::time_point ShellFlashUntil=Clock::time_point::min();
    int cachedShellCapacity=10;
    mutable std::vector<Core::Key> FrozenShell;
    struct Bandwidth {std::size_t Rx=0, Tx=0;};
    std::map<Core::Key,Bandwidth> ScribeRates;
    std::map<Core::Key,std::size_t> ScribeRank, RankAccum;
    Time NextRank=Time::min();
    Bandwidth OriginRates,TotalRates;
    // Public catalog entries, independent of recipient permissions and private secrets.
    struct DexRow {
        std::string Name;
        int Group=0; // Spawns, Scribes, Shards, Worms, Fields
        std::optional<Relic::SharedObject> Object;
        bool Blocked=false;
        std::optional<Core::Key> Key; // Shard/Core preference when no public object is cached
        bool Transient=false;
    };
    std::vector<DexRow> IdentityRows(bool transient=false) const;
    std::vector<DexRow> DexRows() const;
    std::optional<Core::Key> PortalIdentity;
    int PortalScope=0;
    int PortalMouseTail=0,PortalTailPreview=0;
    Window::View PortalTailViewport;
    std::optional<Core::Key> PortalPreviewKey;
    std::optional<DexRow> PreviewCatalogRow() const;
    std::vector<Relic::Prism::Tail> ManagedTailRows() const;
    std::optional<Core::Key> TailAuthor(const Relic::Prism::Tail& tail) const;
    bool CatalogRoster() const;
    bool CatalogPreview() const;
    std::vector<DexRow> RosterRows() const;
    std::optional<Core::Key> CommittedArc() const;
    void PositionPortalContext(bool center=false);
    bool RootAligned() const;
    std::optional<DexRow> CopyTarget() const;
    void AlignPortal();
    void RenewPortalContext();
    bool PortalTitlePreview() const;
    bool CanCompose() const;
    void FocusComposer(int id);
    CharmGrid Picker;
    bool CanCharm() const;
    void CharmHit(int hit,int x=0,int y=0);
    void InsertMessageGlyph(std::string_view glyph);
    void DrawCharms(Canvas& c,int left,int top,int right,int bottom);
    void ActivateCatalogRow(bool composer=true);
    void CommitPortalArc(const Core::Key& key,bool composer,bool center=false);
    bool SpawnAction() const;
    std::optional<Core::Key> PreviewIdentity() const;
    int PortalTailCollection() const;
    std::vector<int> CatalogStops() const;
    bool PortalRowDisabled(int index) const;
    int SelectablePortalRow(int start,int direction) const;
    int WormFocus=0,WormScroll=0;
    // Independent last-visited row in the two Wormhole pickers. Reset when a
    // different Wormhole is opened; a return from Feed/Grow keeps the position.
    int CurrentTerminalHeight=24;
    int PortalCollection=0; // 0 Peer List, 1 Worms, 2 Singularities
    bool PortalTyping=false;
    bool MeritMode=false;
    struct PurgeStatus {Core::Hash Field;unsigned Minimum;std::optional<unsigned> Actual;};
    std::optional<PurgeStatus> PurgeNotice;
    bool PortalRecipientMode=false;
    int PortalActiveField=-1,PortalActiveWorm=-1;
    // Spawn opens an unsent Worm name in the composer.
    bool PortalWormNaming=false,PortalWormPicking=false;
    std::string PortalWormTitle;
    using WormRecord=Relic::WormRecord;
    // The Relic owns PrivateScale secrets, roster and decrypted rolling history.
    // Observer only retains navigation and transient presentation state.
    std::string WormSenderName(const WormRecord& record,
                               const std::array<Core::Byte,8>& prefix) const;
    std::size_t PortalWormCursor=0;
    int PortalActivityFocus=-1,PortalActivityScroll=0;
    // Recipient, optional 54-byte Message and 4-byte Mass are independent
    // bottom-row fields. The transaction is never staged in the display.
    std::string PortalRecipient,PortalAmount,PortalMemo;
    std::optional<Core::Key> PortalRecipientKey; // selected authenticated roster identity, never inferred from a name
    std::size_t PortalMemoCursor=0,PortalAmountCursor=0;
    bool PortalRecipientError=false,PortalAmountError=false;
    std::string PortalText; // Raw lossless clipboard text / ordinary Wormhole input.
    std::size_t PortalMouseStart=std::string_view::npos; // visible byte origin after a text click
    std::size_t PortalTextCursor=0; // Insertion point, as in the economic Message field.
    // Secret window is a self-contained layout workbench. These local entries
    // cannot be interpreted as authenticated remote messages or sent Invites.
    struct WormUiEvent {
        enum class Type { Text, Object, Invite } Kind=Type::Text;
        std::string Label;
        Relic::SharedKind ObjectKind=Relic::SharedKind::Mowsie;
        std::optional<Relic::SharedObject> PublicObject;
        bool Added=false;
        bool Own=false; // signed sender belongs to a loaded local Spawn
        std::string Sender{};
    };
    int WormEventFocus=-1, WormEventScroll=0;
    // -1 = normal Wormhole list; 0 = one combined Wormhole Food picker.
    std::optional<WormUiEvent> PortalComposeObject;
    struct InviteChoice {
        std::string Name;
        bool IsCore=false;
        std::optional<Core::Key> Recipient;
        bool Blocked=false;
        bool IsOwn=false;
    };
    std::vector<InviteChoice> InviteChoices() const;

    bool WormPicker() const;
    bool WormPasteReady() const;
    bool PortalActionReady(int id) const;
    int PortalLeftAction() const;
    bool TerminalPaste=false;
    bool PasteOverflow=false;
    std::string ClipboardNotice;
    Clock::time_point ClipboardNoticeUntil=Clock::time_point::min();
    void ClipboardFeedback(std::string message);
    void InsertPortalPaste(std::string text);
    struct WormListLayout {
        std::vector<int> Groups,Lines,Roofs,Floors;
        int TotalLines=0;
    };
    WormListLayout BuildWormListLayout() const;
    WormUiEvent WormTailView(const Core::Key& arc,const Relic::WormMessage& message) const;
    std::vector<Relic::Prism::Tail> WormTailRows(int worm) const;
    std::optional<WormUiEvent> WormTailAt(int index) const;
    void SeedWormWindow();
    std::optional<Relic::Origin> WormEndpoint(const Core::Key& peer) const;
    void RejectUnnamedWorm();
    void CommitSpawn();
    bool GrowSelectedWorm(const InviteChoice& target);
    void SubmitWormLocal();
    void ActivateWormEvent(int index);

    static constexpr std::array<std::string_view,3> PortalNames{{"Bevels","Worms","Fields"}};
    int PortalFieldCount() const;
    std::string PortalFieldName(int index) const;
    std::string PortalCurrencyName(int index) const;
    std::string PortalFieldHeld(int index) const;
    int PeerRowCount() const;
    int WormVisible(int height) const;
    int ActivityCount() const;
    std::vector<int> FieldActivityIndices(int field) const;
    std::vector<int> PortalActivityIndices() const;
    void ClampPortalActivity(int height);
    static std::string ClipCells(std::string_view value,int width);
    // Amber Mass is an unsigned 4-byte integer. Commas are presentation only.
    static std::optional<std::uint32_t> ParsePortalMass(std::string_view digits);
    // Find the rendered cell for a numeric digit. Formatting commas are never
    // represented in the editable cursor, so movement naturally skips them.
    static std::string PortalGroupedMass(std::string_view digits);
    bool PortalEconomicComposer() const;
    bool PortalTrySubmit();
    std::string PortalOwnName() const;
    std::string PortalHeaderText() const;
    std::string PortalWormClock(int worm) const;
    void ClearPortalDraft();
    void ReturnPortalToActivity();
    void OpenPortalActivity(int index);
    void ClampWormScroll(int height);
    void SetPortalCollection(int choice);
    // Genesis is the first chamber; Fields begin at 1.
    // Per-brick focus: 0 outer frame, 1..9 inner admissibility cursor.
    int FieldFocus=0,FieldScroll=0,FieldControl=0;
    bool TraceOpen=false,TraceEditing=false;
    NumberEditor TraceNumber;
    void TraceEnter();
    void RenderTrace(Canvas& c);
    void NavigateTraceVertical(bool down);
    static constexpr int TraceControls=6;
    static constexpr int TraceMin[TraceControls]={1,1,0,0,1,1},
        TraceMax[TraceControls]={999,65536,0,500,32,Relic::Prism::MaxShell};
    // Matrix: 0 outside, 1 frame, 2 selected recorded line.
    int FieldMatrixFocus=0,FieldMatrixLine=-1,FieldMatrixTop=0;
    bool MatrixFrozen=false;
    Clock::time_point TraceFlashUntil{},AlignFlashUntil{};
    void MatrixCopy(std::string_view data);
    std::deque<std::string> FieldMatrixLog,FieldMatrixFrozen;
    void MatrixFreeze();
    void MatrixLeave();
    void CopyMatrixLine();
    Time NextTraceReport=Time::min(),NextChunkReport=Time::min();
    std::size_t LimitedChunks=0;
    void MatrixAppend(std::string entry);
    void CopyMatrixLog();
    int CachedFieldColumns=2,CachedFieldCapacity=4;
    bool FieldCreating=false;
    int FieldCreateFocus=0; // 0 Cancel; 1 text frame; 2 Field; 3 Salt; 4 Amount
    static constexpr std::array<std::string_view,3> FieldLabels{
        "Field: ","Salt: ","Amount: "};
    // Cursor indexes transient Genesis values; labels remain placeholders.
    std::array<std::string,3> FieldDraft{};
    std::array<std::size_t,3> FieldCursor{};
    std::array<bool,3> FieldInvalid{};
    struct CreatedField {
        Core::Hash Address{};
        Clock::time_point VerdictUntil{};
        int Verdict=Palette::Secondary;
    };
    std::vector<CreatedField> KnownFields; // admitted Fields and saved Continuums awaiting Sync
    void RefreshFieldRows();
    void SetSelectedFieldSlots(std::size_t count);
    int FieldCount() const;
    bool OnNewField() const;
    void FocusField(int index);
    void BeginFieldCreation();
    void EndFieldCreation();
    void FieldGo(int target);
    void FieldArrow(bool horizontal,bool positive);
    void FieldTab(bool backwards);
    // A highlighted colon is the zero-position entry point. Backspace never
    // deletes the label; only typed value glyphs are editable.
    bool FieldEditKey(std::string_view key);
    void GenesisField();
    void RememberField(Core::Hash address);
    void ShowRememberedField(Core::Hash address);
    void SyncField(Core::Hash address);
    int HeaderFlashSelection=0;
    Clock::time_point HeaderFlashUntil=Clock::time_point::min();
    void PurgeField(Core::Hash address);
    void SyncSelectedField();

    std::optional<Core::Key> WormKey(int row) const;
    int WormRow(const Core::Key& key) const;
    struct ShellEntry {Core::Key Signed;};
    std::vector<ShellEntry> ShellRows() const;
    void FocusShellRow(int index,int visible=10);
    void SelectShellEntry();
    Clock::time_point PartialEscapeSince=Clock::time_point::min();
    Clock::time_point MessageUntil=Clock::time_point::min();
    explicit Interface(std::optional<std::uint16_t> listen,std::string bind,
                 std::optional<Relic::Crumb::Entropy> soulcrum=std::nullopt,std::filesystem::path portable={});
    void SaveSettings();
    void ToggleScribe();
    bool ClipboardCopy(const Relic::SharedObject& item);
    void PastePortalInput();
    void SubmitPortalInput();
    std::string CopiedSharedText; // same-session fallback when no system clipboard is available
    void ToggleDexPeer();
    static std::string MeterNumber(double value);
    static std::string RateText(double bytes);
    static std::string PercentText(double value);
    static std::string Decimal(std::uint64_t value);
    // Compact FIELD-ONLY notation: values fit in exactly four columns.
    // Truncation only affects presentation. Stored Mass remains an exact uint64_t.
    static std::string CompactMass(std::uint64_t value);
    void Tick(Clock::time_point now);
    void StartNameEdit();
    void CommitNameEdit();
    void Note(std::string message);
    void Exit();
    std::vector<Core::Key> Keys(bool selectedOnly=false) const;
    // Page-specific drawing: the shared frame owns only chrome and dispatch.
    void RenderRelic(Canvas& c,int centerColumn);
    void RenderPortal(Canvas& c);
    void RenderFields(Canvas& c,Clock::time_point now);
    void Frame(Canvas& c,Clock::time_point now);
    // Page-specific spatial navigation. Shared navigation handles tab transitions.
    void NavigateRelicVertical(bool down);
    void NavigateFieldsVertical(bool down);
    void NavigatePortalVertical(bool down);
    void NavigatePortalTab(bool backwards);
    void NavigatePortalHorizontal(bool right);
    void NavigateVertical(bool down);
    void NavigateHorizontal(bool right);
    void Enter();
    void Key(std::string_view key);
    void ProcessInput(std::string_view bytes);
    void ClickTab(int column,int row);
    void Click(int column,int row);
    std::vector<Canvas::Hit> ClickTargets;

    ViewEvents Events();
    void Run(Session& session);
};
} // namespace Mowsie
