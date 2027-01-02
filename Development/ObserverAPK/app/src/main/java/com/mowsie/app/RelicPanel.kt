package com.mowsie.app

import android.app.KeyguardManager
import android.os.Build
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import androidx.activity.result.contract.ActivityResultContracts
import android.content.Intent
import android.content.ClipData
import android.content.ClipboardManager
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.LayerDrawable
import android.os.Bundle
import android.os.SystemClock
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.TextWatcher
import android.text.InputFilter
import android.text.InputType
import android.text.TextUtils
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.InputMethodManager
import android.widget.*
import androidx.activity.OnBackPressedCallback
import androidx.activity.enableEdgeToEdge
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.doOnNextLayout
import androidx.core.view.doOnPreDraw
import androidx.core.view.WindowInsetsCompat
import androidx.core.widget.doAfterTextChanged
import androidx.core.widget.TextViewCompat
import java.io.File
import java.util.concurrent.Executors

/** The memo editor alone binds these actions. Never send on key-up, hold or modified Enter. */
internal fun submitsQuark(action:Int,key:KeyEvent?):Boolean =
    if(key==null)action==EditorInfo.IME_ACTION_SEND || action==EditorInfo.IME_ACTION_DONE
    else (key.keyCode==KeyEvent.KEYCODE_ENTER || key.keyCode==KeyEvent.KEYCODE_NUMPAD_ENTER) &&
        key.action==KeyEvent.ACTION_DOWN && key.repeatCount==0 && key.hasNoModifiers()

/** The phone is an Observer: view selection and unfinished drafts are local.
 * Relic owns all identities, balances, public references and retained Tails. */
class RelicPanel : AppCompatActivity() {
    private companion object {
        val worker = Executors.newSingleThreadExecutor()
        val images = Executors.newSingleThreadExecutor()
        val ink = 0xffafc5dc.toInt() // same ice blue as the resting tabs
        val dim = 0xff93abc5.toInt()
        val dark = 0xff0b192b.toInt()
        val blue = 0xcc1a3049.toInt()
        val warning = 0xffffac97.toInt()
    }
    private enum class Tab { Etching, Mowsies, Quarks, Worms }
    private enum class Screen { List, Clear, Object, QR, Manage, Flux, Rename, Scan, Review, Shared, Genesis, Spawn,
        Recipient, Amount, Scale, Purge }
    private class Location(val view:Screen,val id:String="",val ref:ScanIdentity?=null){
        var offset=0
        var dismissed:String?=null
        var form:List<Pair<String,Int>> = emptyList()
    }
    private data class Draft(var recipient: String = "",var amount: Long? = null,var body: String = ""){
        fun choose(arc:String){
            // Recheck the amount for a different person, even with an identical name.
            if(recipient!=arc)amount=null
            recipient=arc
        }
        fun matches(payment:QuarkSelection)=recipient==payment.recipient.arc && amount==payment.units
        fun preview(currency:String)=amount?.let{"+"+SaltInput.group(it)+" "+currency}?:"Amount"
    }
    private val drafts = mutableMapOf<String,Draft>()
    private var tab = Tab.Etching
    private var scribes = false
    private var adjustUntil=0L
    private val path = mutableListOf(Location(Screen.List))
    private val here get() = path.last()
    private val arrivingScales=mutableSetOf<TailRow>()
    private var state = PrismState(emptyList(),emptyList())
        set(value){
            // First load and profile recovery must not replay the whole feed.
            val owner=value.rows.firstOrNull()?.arc
            if(owner==null || field.rows.firstOrNull()?.arc!=owner)arrivingScales.clear()
            else if(value.feed!=field.feed){
                arrivingScales.retainAll(value.feed.toSet())
                value.feed.filterTo(arrivingScales){
                    it.kind=="Scale" && it.sender.isNotEmpty() && it.sender!=owner && it !in field.feed
                }
            }
            field=value
        }
    private val me get() = state.rows.first()
    private fun find(id: String) = state.rows.firstOrNull { it.arc==id }
    // Both glass panels use the same inset and the same optical centers.
    private val gutter get()=dp(10)
    // The eye belongs to the fixed pane, not to a spacer in the list.
    private val sill get()=dp(7)
    private val actionHeight get()=rowBody+2*dp(5)
    private val iconSlot get()=dp(54)
    private val cardEnd get()=dp(4)
    private val legacy by lazy { getSharedPreferences("glass",MODE_PRIVATE) }
    private val template by lazy { assets.open("Invoke").use{it.readBytes()} }
    private var profileColor=0xff90ead7.toInt()
    // The QR, lettering and controls use the same unmodified RGB.
    private val themeInk get()=profileColor
    private var prismHue=PrismHue()
    private val ripple by lazy { android.graphics.BitmapFactory.decodeResource(resources,R.drawable.inlay) }
    private var previewHeader:(Int)->Unit={}
    private var flux=Flux.Normal
    private var queuedFlux=Flux.Normal
    private var fluxSerial=0
    private lateinit var root: FrameLayout
    private lateinit var glass: PrismGlass
    private lateinit var frame: LinearLayout
    private lateinit var history: FrameLayout
    private var throughGlass=false
    private var shellDrag:ShellDrag?=null
    private lateinit var header: LinearLayout
    private lateinit var workspace: LinearLayout
    private lateinit var stage: LinearLayout
    private lateinit var rail: LinearLayout
    private lateinit var scroll: ScrollView
    private lateinit var content: LinearLayout
    private lateinit var dock: LinearLayout
    private lateinit var back: OnBackPressedCallback
    private var scanner: ScanPage? = null
    private var pendingImport: FacetImport? = null
    private var readingImage=false
    private val chooseQr=registerForActivityResult(ActivityResultContracts.GetContent()){ uri->
        if(uri!=null && here.view==Screen.Scan)queueImport(FacetImport.picture(uri))
    }
    private var busy = false
    private var resumed = false
    private var link = ""
    private var revision = 0
    private val main = Handler(Looper.getMainLooper())
    private val folder by lazy { File(noBackupFilesDir,"Prism").absolutePath.encodeToByteArray() }

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        enableEdgeToEdge()
        root=FrameLayout(this)
        glass=PrismGlass(this).also { it.color(themeInk) }
        frame=column()
        root.addView(frame,-1,-1)
        header=column().apply {visibility=View.GONE}
        workspace=object:LinearLayout(this){
            override fun onMeasure(widthMeasureSpec:Int,heightMeasureSpec:Int){
                if(dock.childCount!=0)placeFacet(
                    MeasureSpec.getSize(widthMeasureSpec)-paddingLeft-paddingRight,
                    MeasureSpec.getSize(heightMeasureSpec)-paddingTop-paddingBottom)
                super.onMeasure(widthMeasureSpec,heightMeasureSpec)
            }
        }.apply {
            orientation=LinearLayout.VERTICAL
            background=sheet(false)
            clipToOutline=true
            setPadding(dp(1),dp(1),dp(1),dp(1))
            addOnLayoutChangeListener { _,_,top,_,_,_,_,_,_->glass.belowHeader(top) }
        }
        stage=column()
        rail=column().apply {
            // Gaps between controls must not activate shared cards below.
            setOnTouchListener { _,_->true }
        }
        dock=column()
        content=column().apply {setPadding(gutter,dp(1),gutter,dp(12))}
        scroll=object:ScrollView(this){
            override fun dispatchDraw(canvas:android.graphics.Canvas){
                if(clipToPadding){super.dispatchDraw(canvas);return}
                // An inscription and its glass are a single moving object.
                // Clip only at the physical viewport, never at safe insets.
                val mark=canvas.save()
                canvas.clipRect(0,scrollY,width,scrollY+height)
                super.dispatchDraw(canvas)
                canvas.restoreToCount(mark)
            }
        }.apply {
            addView(content,-1,-2)
            isVerticalScrollBarEnabled=false
            isVerticalFadingEdgeEnabled=true
            setFadingEdgeLength(dp(8))
            setOnScrollChangeListener { _,_,_,_,_->if(glass.code!=null)glass.invalidate() }
        }
        frame.addView(header,-1,-2)
        frame.addView(workspace,LinearLayout.LayoutParams(-1,0,1f))
        // Fixed glass floats above history. Reserve both measured heights
        // before restoring an offset, including a multiline draft or attachment.
        history=object:FrameLayout(this){
            override fun onMeasure(widthMeasureSpec:Int,heightMeasureSpec:Int){
                measureChild(stage,widthMeasureSpec,heightMeasureSpec)
                measureChildWithMargins(rail,widthMeasureSpec,0,heightMeasureSpec,0)
                // Give the list a real viewport behind the header and down
                // to the physical edge. Equal insets preserve its rest position,
                // scroll range and last safe tap target. The panes never move.
                val gap=if(throughGlass)dp(10)+workspace.paddingTop else 0
                val above=if(throughGlass)header.measuredHeight else 0
                val below=if(throughGlass)workspace.paddingBottom+frame.paddingBottom+root.paddingBottom+dock.measuredHeight else 0
                val margins=scroll.layoutParams as FrameLayout.LayoutParams
                margins.topMargin=-(above+gap)
                margins.bottomMargin= -below
                // Only a pinned title needs an inter-row gap. The first
                // list pane still shares the title's top coordinate.
                val top=stage.measuredHeight+above+gap+if(stage.measuredHeight>0)dp(10) else 0
                val bottom=below+if(rail.childCount>0)rail.measuredHeight else 0
                if(scroll.paddingTop!=top || scroll.paddingBottom!=bottom){
                    // Keep the latest message above a growing draft, but
                    // never pull someone out of an older part of history.
                    if(rail.hasFocus() && bottom>scroll.paddingBottom && !scroll.canScrollVertically(1))
                        scroll.doOnNextLayout{if(rail.hasFocus())scroll.scrollTo(0,content.height)}
                    scroll.setPadding(0,top,0,bottom)
                }
                super.onMeasure(widthMeasureSpec,heightMeasureSpec)
            }
        }
        history.addView(scroll,-1,-1)
        history.addView(stage,-1,-2)
        history.addView(rail,FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM).apply{
            leftMargin=gutter;rightMargin=gutter
        })
        workspace.addView(history,LinearLayout.LayoutParams(-1,0,1f))
        workspace.addView(dock,-1,-2)
        ViewCompat.setOnApplyWindowInsetsListener(root) { _, inset ->
            val bars=inset.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            val ime=inset.getInsets(WindowInsetsCompat.Type.ime()).bottom
            // Only the controls respect the safe area. The stationary sky and
            // its rays extend behind the navigation bar to the display edge.
            glass.safeArea(bars.left,bars.top,bars.right,bars.bottom)
            root.setPadding(bars.left,bars.top,bars.right,bars.bottom)
            val air=dp(10)
            frame.setPadding(air,air,air,air+(ime-bars.bottom).coerceAtLeast(0))
            inset
        }
        setContentView(FrameLayout(this).apply {
            addView(glass,-1,-1)
            addView(root,-1,-1)
        })
        back=object:OnBackPressedCallback(false) {
            override fun handleOnBackPressed() { if(!busy)pop() }
        }
        onBackPressedDispatcher.addCallback(this,back)
        if(saved==null && intent.flags and Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY==0)
            acceptShare(intent)
        label("Opening Prism…")
        open("")
        if(saved==null)root.partDoors()
    }

    // Reusable high-contrast glass controls. All actions have a 48dp hit target.
    private fun column()=LinearLayout(this).apply { orientation=LinearLayout.VERTICAL }
    private fun strip()=LinearLayout(this).apply { gravity=Gravity.CENTER_VERTICAL }
    private fun pane(fill:Int=blue,edge:Int=0x294d83b4)=GradientDrawable().apply {
        setColor(fill.opacity(flux.glassAlpha(Color.alpha(fill)))); cornerRadius=dp(PRISM_RADIUS_DP).toFloat()
        if(edge!=0)setStroke(dp(1),edge)
    }
    // Both cuts belong to the glass behind the controls. ChasedGlass is
    // first so the layer list keeps its rounded outline for clipping.
    private fun sheet(top:Boolean,etching:ObserverEtching?=null):android.graphics.drawable.Drawable {
        val pane=ChasedGlass(top,themeInk,resources.displayMetrics.density,ripple)
        pane.flux(flux,!top && (here.view==Screen.Clear || here.view==Screen.Flux ||
            here.view==Screen.QR || here.view==Screen.Review || here.view==Screen.Shared || here.view==Screen.Scan))
        return if(etching==null)pane else LayerDrawable(arrayOf(pane,etching))
    }
    private fun text(value:String,size:Int=15,color:Int=ink,bold:Boolean=false)=TextView(this).apply {
        text=value;textSize=size.toFloat()
        setTextColor(color)
        if(bold)setTypeface(Typeface.DEFAULT,Typeface.BOLD)
    }
    private fun LinearLayout.put(v:View,w:Int=-1,h:Int=-2,weight:Float=0f,gap:Int=0) {
        addView(v,LinearLayout.LayoutParams(w,h,weight).apply { topMargin=dp(gap) })
    }
    private fun LinearLayout.flex(v:View,h:Int=-2)=put(v,0,h,1f)
    private fun add(v:View,gap:Int=10) = content.put(v,gap=if(throughGlass && content.childCount==0)0 else gap)
    private fun label(value:String,size:Int=15,color:Int=dim,bold:Boolean=false)=
        text(value,size,color,bold).also { add(it) }
    private fun View.hit(title:String="",action:()->Unit) {
        if(title.isNotEmpty())contentDescription=title
        isFocusable=true
        isSoundEffectsEnabled=false
        setOnClickListener {
            if(busy || !resumed)return@setOnClickListener
            val page=here
            val shell=scribes
            clearIssue()
            action()
            if(here===page && shell==scribes)root.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK)
        }
        accessibilityDelegate=object:View.AccessibilityDelegate(){
            override fun onInitializeAccessibilityNodeInfo(host:View,info:android.view.accessibility.AccessibilityNodeInfo){
                super.onInitializeAccessibilityNodeInfo(host,info);info.className="android.widget.Button"
            }
        }
    }
    private fun button(value:String,primary:Boolean=false,action:()->Unit)=
        text(value,16,if(primary)dark else themeInk,true).apply{
            gravity=Gravity.CENTER;minHeight=dp(49);setPadding(dp(6),dp(8),dp(6),dp(8))
            background=if(primary)pane(themeInk,0) else pane()
            hit(action=action)
        }
    private fun edit(hintText:String,numeric:Boolean=false,initial:String="",feed:Boolean=false):EditText=
        (if(!feed)EditText(this) else object:androidx.appcompat.widget.AppCompatEditText(this@RelicPanel){
            override fun onTextContextMenuItem(id:Int):Boolean{
                if(id==android.R.id.paste || id==android.R.id.pasteAsPlainText){
                    pasteFeed(this);return true
                }
                return super.onTextContextMenuItem(id)
            }
        }).apply{
        hint=hintText;setTextColor(ink);setHintTextColor(dim);textSize=16f
        setSingleLine(true);isSaveEnabled=false
        inputType=if(numeric)InputType.TYPE_CLASS_NUMBER else InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        imeOptions=android.view.inputmethod.EditorInfo.IME_ACTION_DONE
        background=pane(0xe713253e.toInt());minHeight=dp(50)
        setPadding(dp(13),dp(10),dp(12),dp(10))
        setText(initial);setSelection(length())
        doAfterTextChanged { if(hasFocus())clearIssue() }
    }
    private fun saltEditor(hint:String,initial:Long?=null)=edit(hint,initial=initial?.let{group(it)}?:"").apply{
        // Request a numeric keyboard but keep formatting punctuation in the Editable.
        setRawInputType(InputType.TYPE_CLASS_NUMBER)
        var formatting=false
        filters=arrayOf(InputFilter{src,start,end,dest,left,right->
            if(formatting || (end-start<=32 && SaltInput.accepts(src.subSequence(start,end)) &&
                dest.length-(right-left)+(end-start)<=32))null
            else dest.subSequence(left,right)
        })
        addTextChangedListener(object:TextWatcher{
            var deletion=0
            var caret=0
            override fun beforeTextChanged(s:CharSequence,start:Int,count:Int,after:Int){
                if(formatting)return
                deletion=if(count==1 && after==0 && s[start]==',' && selectionStart==selectionEnd)
                    (if(selectionStart>start)-1 else 1) else 0
            }
            override fun onTextChanged(s:CharSequence,start:Int,before:Int,count:Int){
                if(!formatting)caret=start+count
            }
            override fun afterTextChanged(s:Editable){
                if(formatting)return
                val result=SaltInput.format(s.toString(),caret,deletion)
                if(result.display!=s.toString()){
                    formatting=true
                    try {
                        s.replace(0,s.length,result.display)
                        setSelection(result.caret.coerceAtMost(s.length))
                    }finally{formatting=false}
                }
                setTextColor(if(s.isNotEmpty() && SaltInput.parse(s)==null)warning else ink)
            }
        })
    }
    // A rejected edit leaves the selection intact. No meter or warning.
    private fun limitInput(input:EditText,limit:Int){
        input.filters=input.filters+InputFilter { src,start,end,dest,from,to ->
            if(TextBudget.fits(dest,from,to,src,start,end,limit))null
            else dest.subSequence(from,to)
        }
    }
    private fun bounded(hint:String,limit:Int=TextBudget.NAME,initial:String=""):EditText {
        val input=edit(hint,initial=initial)
        limitInput(input,limit)
        add(input)
        return input
    }
    private fun EditText.bytes()=text.toString().trim().encodeToByteArray()
    // A failed action stays with its controls. Nothing is queued, floated
    // over the glass, or sent to Android's notification surface.
    private var issueLine:TextView?=null
    private fun clearIssue(){
        issueLine?.let { rail.removeView(it) }
        issueLine=null
    }
    private fun issue(message:String){
        val line=issueLine ?: text("",14,warning).apply {
            setPadding(dp(12),dp(4),dp(12),dp(4))
            accessibilityLiveRegion=View.ACCESSIBILITY_LIVE_REGION_POLITE
            isSaveEnabled=false
            rail.addView(this,0,LinearLayout.LayoutParams(-1,-2))
            issueLine=this
        }
        line.text=message
    }
    private fun title(value:String) { label(value,22,ink,true) }
    private val routed get()=link=="live" || link=="remembered"
    // All writes and network operations share one worker, never the UI thread.
    private fun <T> work(job:()->T, failure:String="Couldn’t save changes.", done:(T)->Unit) {
        if(busy)return
        busy=true
        worker.execute {
            val r=runCatching(job)
            main.post {
                if(isDestroyed || isFinishing)return@post
                busy=false
                r.onSuccess(done).onFailure {
                    // Exception text can include native diagnostics. Keep
                    // feedback specific to the action, never the exception.
                    if(state.rows.isEmpty() && content.childCount==1 && vault==null){
                        label(failure);add(button("Retry"){recreate()})
                    }else issue(failure)
                }
                readImport()
            }
        }
    }
    private fun rgb(c:Int)="#%06X".format(java.util.Locale.ROOT,c and 0xffffff).encodeToByteArray()
    private fun opened():Triple<PrismState,Int,Flux>{
        val accent=Relic.accent().decodeToString()
        val tint=if(accent.isEmpty())0xff90ead7.toInt() else Color.parseColor(accent)
        return Triple(Relic.snapshot(),tint,Flux.entries[Relic.flux()])
    }
    private fun enter(profile:Triple<PrismState,Int,Flux>){
        state=profile.first
        prismHue=PrismHue()
        profileColor=profile.second
        fluxSerial++
        flux=profile.third
        queuedFlux=flux
        glass.flux(flux)
        glass.color(profileColor)
        collapse()
    }
    private fun open(name:String) {
        val dir=folder
        work({
            val previous=if(name.isEmpty() && legacy.contains("theme"))
                rgb(legacy.getInt("theme",0)) else byteArrayOf()
            if(Relic.open(dir,name.encodeToByteArray(),template,previous).isEmpty())null else {
                val profile=opened()
                // Retire the one old app-wide setting only after native save
                // and re-read. Never pass it to another recovered identity.
                if(previous.isNotEmpty() && Relic.accent().isNotEmpty())legacy.edit().remove("theme").commit()
                profile
            }
        },if(name.isEmpty())"Couldn’t open your Prism." else "Couldn’t create your Mowsie.") {
            if(it==null)welcome() else enter(it)
        }
    }
    private fun saveTint(c:Int){
        if(busy || c==profileColor){previewHeader(profileColor);glass.color(profileColor);return}
        val offset=scroll.scrollY
        work({runCatching { Relic.saveAccent(rgb(c)) }}){result->
            if(result.isSuccess)profileColor=c
            glass.color(profileColor)
            render()
            if(result.isFailure)issue("Color not saved.")
            scroll.doOnNextLayout { scroll.scrollTo(0,offset) }
        }
    }
    private fun welcome(){
        clearIssue()
        content.removeAllViews()
        title("Name your Mowsie")
        val name=bounded("Public name")
        add(button("Create",true) {
            val n=name.text.toString().trim()
            if(n.isEmpty())issue("Choose a name.") else open(n)
        })
        add(button("Recover"){authenticate(Vault.Recover)})
        label("No app password. Anyone with your unlocked phone can use Mowsie.",14)
        label("Uninstalling erases local data. Your 12 Crumbs restore your identity, not your history. Avoid real funds and sensitive data.",14)
    }
    private fun change(job:()->ByteArray, done:(String)->Unit){
        work({ job().decodeToString() to Relic.snapshot() }) { (id,updated)->
            state=updated;done(id)
        }
    }

    // Clear is the root, not an extra page on top of the last list.
    private fun collapse(){
        scribes=false
        path.clear();path.add(Location(Screen.Clear));render()
    }
    private fun home(t:Tab=Tab.Etching){
        tab=t;scribes=false;path.clear();path.add(Location(Screen.List));render()
    }
    private fun push(view:Screen,id:String="",ref:ScanIdentity?=null){
        here.offset=scroll.scrollY
        // Only transient public forms are resumable. Crumbs/Recover never
        // enter the navigation stack or these draft snapshots.
        if(vault==null && here.view in listOf(Screen.Genesis,Screen.Spawn,Screen.Amount,Screen.Rename)){
            here.form=formFields().map{it.text.toString() to it.selectionStart}
        }
        path.add(Location(view,id,ref));render()
    }
    private fun formFields()=(0 until content.childCount).mapNotNull{content.getChildAt(it) as? EditText}
    private fun pop(){
        if(vault!=null){exitVault();return}
        // My Prism opened over a root list closes to the crystal. A link in
        // a conversation or a scan still has its own return destination.
        if(here.view==Screen.QR && here.id==me.arc && path.size==2 && path.first().view==Screen.List){
            collapse();return
        }
        if(path.size==1 && scribes){scribes=false;render();return}
        if(path.size==1){ collapse();return }
        path.removeAt(path.lastIndex);render(restoring=true)
    }
    private fun choose(t:Tab){
        if(tab!=t)home(t)
        else if(here.view==Screen.List)collapse()
        else home(t)
    }
    private fun select(row:FacetRow){
        tab=when(row.kind){"Field"->Tab.Quarks;"Worm"->Tab.Worms;else->Tab.Mowsies}
        if(row.kind!="Scribe")scribes=false
        path.clear();path.add(Location(Screen.List));push(Screen.Object,row.arc)
    }
    private fun makeHeader(){
        header.removeAllViews()
        // Home keeps the full navigation plate, with no tab selected.
        header.visibility=View.VISIBLE
        val unit=resources.displayMetrics.density
        // Both panes have the same edge and the same amount of air.
        (workspace.layoutParams as LinearLayout.LayoutParams).topMargin=dp(10)
        val eye=vault==null && here.view!=Screen.Scan && resources.configuration.screenHeightDp>=520
        // Scrolling content can pass behind the foreground planes.
        val flowing=when(here.view){
            Screen.List,Screen.Recipient,Screen.Scale,Screen.Amount,Screen.Genesis,Screen.Spawn,
            Screen.Manage,Screen.Scan -> true
            else -> false
        }
        val windowCut=if(vault==null && here.view!=Screen.Scan)
            ObserverEtching(themeInk,unit,showEye=eye,pupil=sill+actionHeight*.5f) else null
        workspace.background=sheet(false,windowCut)
        val pinned=here.view==Screen.Object && find(here.id)?.blocked==false
        val qr=here.view==Screen.QR || here.view==Screen.Review || here.view==Screen.Shared
        throughGlass=vault==null && (flowing || pinned || qr)
        for(parent in arrayOf(root,frame,workspace,history)){
            parent.clipChildren=!throughGlass
            parent.clipToPadding=!throughGlass
        }
        workspace.clipToOutline=!throughGlass
        header.translationZ=if(throughGlass)1f else 0f
        scroll.clipToPadding=!throughGlass
        scroll.isVerticalFadingEdgeEnabled=!throughGlass
        scroll.overScrollMode=if(throughGlass)View.OVER_SCROLL_NEVER else View.OVER_SCROLL_IF_CONTENT_SCROLLS
        workspace.setPadding(dp(1),sill,dp(1),sill)
        content.setPadding(gutter,0,gutter,content.paddingBottom)
        val pendants=ObserverEtching(themeInk,unit,header=true)
        header.background=sheet(true,pendants)
        val own=(here.view==Screen.QR || here.view==Screen.Manage || here.view==Screen.Flux) && here.id==me.arc
        val receive=here.view==Screen.Scan || here.view==Screen.Review
        val name=text(me.name,24,themeInk,true).apply {
            gravity=Gravity.CENTER
            textAlignment=View.TEXT_ALIGNMENT_CENTER
            includeFontPadding=false
            letterSpacing=.025f
            maxLines=1;ellipsize=TextUtils.TruncateAt.END
            // Center gravity splits the padding difference between both sides.
            setPadding(dp(60),dp(5)+2*minOf(3,dp(1)),dp(60),0)
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,15,24,1,
                android.util.TypedValue.COMPLEX_UNIT_SP)
        }
        header.put(name,h=dp(54))
        val tabs=strip()
        var selected:TextView?=null
        for(t in Tab.entries){
            val active=t==tab && !receive && !own && here.view!=Screen.Clear && here.view!=Screen.Rename
            val v=text(t.name,15,if(active)themeInk else ink,true).apply {
                gravity=Gravity.CENTER;isSelected=active;maxLines=1
                TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,11,15,1,
                    android.util.TypedValue.COMPLEX_UNIT_SP)
                if(active)background=Planchette(themeInk,unit)
                hit{choose(t)}
            }
            if(active)selected=v
            tabs.flex(v,dp(48))
        }
        // QR drag recolors mounted ink. On save, render() builds every
        // card with the committed profile accent.
        previewHeader={color->
            name.setTextColor(color)
            pendants.accent(color)
            windowCut?.accent(color)
            selected?.setTextColor(color)
            (selected?.background as? Planchette)?.accent(color)
        }
        tabs.setPadding(dp(4),0,dp(4),dp(4))
        // The marker sits at the exact center of its TextView. Use those
        // same laid-out centers for D, even when equal weights round apart.
        tabs.addOnLayoutChangeListener { _,_,_,_,_,_,_,_,_ ->
            fun center(v:View)=tabs.left+v.left+v.width*.5f
            val a=center(tabs.getChildAt(0))
            val b=center(tabs.getChildAt(tabs.childCount-1))
            pendants.align(a,b)
            val margin=maxOf(minOf(a,b),header.width-maxOf(a,b))
            val inset=maxOf(dp(60),kotlin.math.ceil(margin).toInt()+dp(19))
            if(name.paddingLeft!=inset)name.setPadding(inset,name.paddingTop,inset,0)
        }
        header.put(tabs)
    }
    private fun render(restoring:Boolean=false){
        shellDrag?.cancel();shellDrag=null
        val loc=here
        // A picker is still inside its Field. Leaving that stack never
        // leaves a payable selection. Keep typed notes, not empty drafts.
        val pending=drafts.iterator()
        while(pending.hasNext()){
            val (arc,d)=pending.next()
            if(d.recipient.isNotEmpty() && path.none{it.view==Screen.Object && it.id==arc}){
                if(d.body.isBlank())pending.remove() else d.amount=null
            }
        }
        if(loc.view!=Screen.Flux && flux!=queuedFlux)saveFlux()
        val shellPage=loc.view==Screen.List && tab==Tab.Mowsies && scribes
        if(!shellPage)adjustUntil=0L
        revision++
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
        scanner?.Exit();scanner=null
        content.background=null
        closeVault()
        startProjection()
        workspace.foreground=null
        glass.project(null)
        glass.shield(false)
        glass.tabs.clear()
        content.setOnClickListener(null)
        content.isClickable=false;content.isFocusable=false
        content.contentDescription=null;content.accessibilityDelegate=null
        content.removeAllViews();stage.removeAllViews();dock.removeAllViews()
        stage.setPadding(0,0,0,0)
        clearIssue()
        rail.removeAllViews();rail.background=null
        dock.animate().cancel();dock.alpha=1f
        dock.setPadding(0,0,0,0);dock.background=null
        glass.aboveControls(0)
        scroll.scrollTo(0,0)
        val clear=loc.view==Screen.Clear
        back.isEnabled=!clear
        val preview=loc.view==Screen.Flux
        val projected=loc.view==Screen.QR || loc.view==Screen.Shared || loc.view==Screen.Review
        val projection=projected || loc.view==Screen.Purge || loc.view==Screen.Manage
        val centered=loc.view==Screen.Manage || loc.view==Screen.Rename ||
            loc.view==Screen.Genesis || loc.view==Screen.Spawn
        scroll.isFillViewport=clear || projected || preview || centered
        content.gravity=if(centered)Gravity.CENTER_VERTICAL else Gravity.TOP
        content.setPadding(gutter,0,gutter,if(centered || projected)0 else dp(10))
        glass.frost(clear || preview,preview,clear || preview || projected || loc.view==Screen.Scan || loc.view==Screen.Manage)
        // Clear leaves the empty etched pane in front of the turning Prism.
        makeHeader()
        scroll.animate().cancel()
        scroll.alpha=when {
            clear || loc.view==Screen.Scan || flux==Flux.Off || (shellPage && adjustUntil>SystemClock.uptimeMillis()) -> 1f
            projection -> .05f
            else -> .32f
        }
        if(scroll.alpha<1f)scroll.animate().alpha(1f).setDuration(if(projection)220L else 160L).start()
        val item=find(loc.id)
        when(loc.view){
            Screen.Clear -> prismHome()
            Screen.Flux -> fluxControls()
            Screen.List -> listing()
            Screen.Scan -> receive()
            Screen.Review,Screen.Shared -> projection(loc.ref!!,true)
            Screen.Rename -> rename()
            Screen.Genesis,Screen.Spawn -> creation(loc.view==Screen.Genesis)
            else -> if(item==null)label("This item is no longer available.") else when(loc.view){
                Screen.QR -> facet(item)
                Screen.Manage -> management(item)
                Screen.Object -> details(item,if(restoring)loc.offset else null)
                Screen.Recipient,Screen.Scale -> pick(item)
                Screen.Amount -> amount(item)
                Screen.Purge -> purge(item)
                else -> Unit
            }
        }
        if(restoring){
            if(loc.form.isNotEmpty()){
                formFields().zip(loc.form).forEach{(input,entry)->
                    input.setText(entry.first)
                    input.setSelection(entry.second.coerceIn(0,input.length()))
                }
                loc.form=emptyList()
            }
            val serial=revision
            scroll.doOnNextLayout{if(serial==revision)scroll.scrollTo(0,loc.offset)}
        }
    }

    private fun effects()=resumed && vault==null && glass.allowsMotion && flux!=Flux.Off
    private fun flash(lens:ScanPage?=null){
        val token=revision
        if(!effects())return
        // The entry pulse belongs to the actual preview square. Its bounds
        // follow that view through layout, scrolling, rotation and insets.
        val host:View=lens ?: workspace
        host.doOnPreDraw {
            if(token!=revision || !effects() || (lens!=null && scanner!==lens))return@doOnPreDraw
            val mode=if(lens!=null)MoltenCorona.Mode.Open else MoltenCorona.Mode.Etch
            val light=MoltenCorona(mode,resources.displayMetrics.density,::effects)
            if(lens==null){
                val anchor=glass.code
                light.centerY=if(anchor==null)glass.artHeight*.5f else {
                    val pos=IntArray(2)
                    workspace.getLocationInWindow(pos)
                    val top=pos[1]
                    anchor.getLocationInWindow(pos)
                    pos[1]-top+anchor.height*.5f
                }
            }
            host.foreground=light
            host.postDelayed({if(host.foreground===light)host.foreground=null},light.duration+100L)
        }
        host.postInvalidateOnAnimation()
    }

    private fun prismHome(){
        content.hit("Receive a Facet"){push(Screen.Scan)}
        facetKey("My QR"){push(Screen.QR,me.arc)}
    }

    // One anchor on all faces. A press carried over from the previous page
    // must never etch a newly recognized reference or operate the next menu.
    private fun facetKey(description:String,ready:Boolean=false,
                         clear:(()->Unit)?=null,action:()->Unit){
        // The glow belongs to the dock, underneath the glass, never over
        // the key's face. Its reach does not enlarge the interactive square.
        val mode=if(ready)MoltenCorona.Mode.Ready else MoltenCorona.Mode.Idle
        dock.background=MoltenCorona(mode,resources.displayMetrics.density){
            effects() && (ready || flux.moving)
        }.also{
            it.keySide=actionHeight.toFloat()
            it.centerY=keyGap+actionHeight*.5f
        }
        val page=here
        val token=revision
        val key=FacetButton(this,themeInk,true,large=true).apply{
            background=foregroundPlate()
            hit(description){if(page===here && revision==token)action()}
            if(clear!=null){
                setOnLongClickListener {
                    if(resumed && !busy && page===here && revision==token)clear()
                    true
                }
                ViewCompat.addAccessibilityAction(this,"Clear pending Facet"){_,_->performLongClick()}
            }
        }
        dock.put(key,w=actionHeight,h=actionHeight)
        (key.layoutParams as LinearLayout.LayoutParams).gravity=Gravity.CENTER_HORIZONTAL
        if(ready){
            key.isEnabled=false
            key.postDelayed({
                if(key.isAttachedToWindow && revision==token && page===here)key.isEnabled=true
            },android.view.ViewConfiguration.getDoubleTapTimeout().toLong())
        }
    }

    // Back from a private workspace goes to its menu; its Facet goes to
    // the public QR. Neither recovery material nor its form enters the stack.
    private fun publicFace(){
        if(vault!=null)closeVault()
        if(here.view==Screen.Flux)path.removeAt(path.lastIndex)
        if(here.view==Screen.Manage)pop()
    }

    private fun facetHeading(title:String,own:Boolean=false):TextView {
        label(if(own)"PRISM" else "FACET",13,themeInk,true).apply {
            gravity=Gravity.CENTER;letterSpacing=.16f
        }
        return text(title,23,ink,true).apply {
            gravity=Gravity.CENTER;minHeight=dp(48)
            add(this,1)
        }
    }
    private fun facet(row:FacetRow){
        val ref=ScanProtocol.project(row)
        if(ref!=null)projection(ref,false,row) else label("Reference unavailable.")
    }
    // The same underlay on every public, saved, shared or pending QR and
    // on the live finder. The code, quiet zone and exported image stay clean.
    private fun projectWindow(tile:View){
        glass.project(tile)
        // The QR or lens and its underlay share a scrolling parent. Use its actual
        // measured bounds so the IME and compact layouts cannot separate them.
        val melt=MoltenCorona(MoltenCorona.Mode.Camera,resources.displayMetrics.density){
            glass.code===tile && !readingImage && effects() && flux.moving
        }
        content.background=melt
        tile.addOnLayoutChangeListener{_,left,top,right,bottom,_,_,_,_->
            melt.aperture.set(left.toFloat(),top.toFloat(),right.toFloat(),bottom.toFloat())
            content.invalidate()
            glass.invalidate()
        }
    }

    private fun ambiguous(arc:String)=state.rows.any{it.arc!=arc && it.shortArc==shortKey(arc)}
    // Addresses in lists, pickers and review cards are part of the row's hit area.
    private fun keyLabel(arc:String,size:Int=14)=text(shortKey(arc),size,dim).apply{
        typeface=Typeface.MONOSPACE
        maxLines=1;ellipsize=TextUtils.TruncateAt.MIDDLE
        textDirection=View.TEXT_DIRECTION_LTR
    }
    private fun address(arc:String,ref:ScanIdentity?=null){
        val key=keyLabel(arc).apply{
            gravity=Gravity.CENTER;minHeight=captionSlot
            if(ref==null)return@apply
            val restore=Runnable{text=shortKey(arc);setTextColor(dim)}
            fun copy(kind:String,value:String){
                try{
                    getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText(kind,value))
                    removeCallbacks(restore)
                    text="$kind copied";setTextColor(themeInk)
                    postDelayed(restore,1150)
                }catch(_:RuntimeException){issue("Clipboard unavailable.")}
            }
            hit("Copy Facet. Hold to copy Arc "+shortKey(arc)){copy("Facet",ref.Text)}
            setOnLongClickListener { if(!busy && resumed)copy("Arc",arc);true }
        }
        add(key,0)
        if(ambiguous(arc))label("Another Facet has the same abbreviation. Copy and compare the full Arcs.",14,warning)
    }
    private fun projection(ref:ScanIdentity,received:Boolean,row:FacetRow?=null){
        val own=row?.arc==me.arc
        // A Scribe still shares a Mowsie wire reference. Only the local
        // heading uses its role; names, Arcs and QR bytes are untouched.
        val kind=if(own)"PRISM" else (row?.kind ?: ref.Kind).uppercase(java.util.Locale.ROOT)
        val heading=text(kind,16,themeInk,true).apply {
            gravity=Gravity.CENTER;letterSpacing=.16f;minHeight=dp(48)
        }
        add(heading,0)
        val caption=text(ref.Name,23,ink,true).apply {
            gravity=Gravity.CENTER
            includeFontPadding=false;minHeight=captionSlot
            maxLines=1;ellipsize=TextUtils.TruncateAt.END
            if(own)hit("Edit Prism name"){push(Screen.Rename)}
        }
        val nameColor=when{own->themeInk;row?.blocked==true->dim;else->ink}
        caption.setTextColor(nameColor)
        val tile=PublicCode(this,ref.Text,profileColor).apply {
            fun share(){
                if(!busy && resumed && isAttachedToWindow)
                    runCatching { shareImage() }.onFailure { issue("Could not share this QR.") }
            }
            hit("Copy "+ref.Kind+" QR"){
                runCatching { copyImage() }.onSuccess {
                    caption.text="Copied"
                    caption.postDelayed({caption.text=ref.Name},900)
                }.onFailure { issue("Could not copy this QR.") }
            }
            ViewCompat.addAccessibilityAction(this,"Share QR"){_,_->share();true}
            // A pending scan can be dismissed by holding the code itself.
            // Saved, public QRs retain the hold-and-drag tint gesture.
            if(received && find(ref.PublicKey)==null){
                setOnLongClickListener {
                    if(isAttachedToWindow && !busy && resumed && here.ref==ref)pop()
                    true
                }
            }else colorGesture(prismHue,{profileColor},::share){c,final->
                color=c
                heading.setTextColor(c)
                if(own)caption.setTextColor(c)
                (dock.getChildAt(0) as? FacetButton)?.tint(c)
                previewHeader(c)
                glass.color(c)
                if(final)saveTint(c)
            }
        }
        val side=dp(278)
        content.addView(tile,LinearLayout.LayoutParams(side,side).apply{
            gravity=Gravity.CENTER_HORIZONTAL;topMargin=dp(6)
        })
        projectWindow(tile)
        address(ref.PublicKey,ref)
        add(caption,0)
        if(!received && row!=null){
            facetKey("Manage "+row.name){push(Screen.Manage,row.arc)}
            return
        }
        val known=find(ref.PublicKey)
        when{
            known!=null && !ref.matches(known) -> label("That address belongs to a different kind of object.",15,warning)
            known?.blocked==true -> label("This address is blocked.",15,warning)
            known!=null -> {
                facetKey("Manage "+known.name){push(Screen.Manage,known.arc)}
                return
            }
            else -> {
                val page=here
                facetKey("Etch "+ref.Name+" into Prism. Hold to clear.",ready=true,clear={pop()}){
                    if(here===page && find(ref.PublicKey)==null)etch(ref)
                    else render()
                }
                return
            }
        }
        facetKey("Dismiss reference"){pop()}
    }

    private fun etch(ref:ScanIdentity){
        val page=here
        change({Relic.follow(ref.Text.encodeToByteArray())}){arc->
            val added=find(arc)
            if(here!==page || added==null || arc!=ref.PublicKey || !ref.matches(added)){
                render();return@change
            }
            // Entering by camera returns to the crystal. A shared Facet
            // stays above its conversation so Back restores the draft.
            if(page.view==Screen.Review && path.getOrNull(path.lastIndex-1)?.view==Screen.Scan){
                collapse()
            }else{
                path[path.lastIndex]=Location(Screen.QR,arc).also{it.offset=scroll.scrollY}
                render(restoring=true)
            }
            flash()
            val key=dock.getChildAt(0) ?: return@change
            key.isEnabled=false
            key.postDelayed({key.isEnabled=true},android.view.ViewConfiguration.getDoubleTapTimeout().toLong())
        }
    }

    // Equal height Arc and name targets. Mirror the Arc's lower blank
    // space below the name, giving the text and the key equal visual gaps.
    private val arcHeight by lazy {
        val metrics=text("",14).apply{typeface=Typeface.MONOSPACE}.paint.fontMetricsInt
        metrics.bottom-metrics.top
    }
    private val captionSlot by lazy {maxOf(dp(48),text("",23,ink,true).lineHeight+dp(6),arcHeight)}
    private val keyGap get()=maxOf(dp(14),(captionSlot-arcHeight)/2)
    private fun placeFacet(width:Int,height:Int){
        val p=FacetPlacement.fit(width-2*gutter,height,actionHeight,captionSlot,keyGap,
            resources.displayMetrics.density)
        if(dock.paddingBottom!=p.foot || dock.paddingTop!=keyGap)
            dock.setPadding(gutter,keyGap,gutter,p.foot)
        // Don't let the empty space below the key shrink the Prism.
        val axis=2*p.top+p.side
        glass.aboveControls((height-axis).coerceAtLeast(actionHeight))
        val tile=glass.code
        if(tile!=null){
            val lp=tile.layoutParams
            if(lp.width!=p.side){
                lp.width=p.side;lp.height=p.side;tile.layoutParams=lp
            }
            val pad=p.top-dp(54)
            if(content.paddingTop!=pad)content.setPadding(gutter,pad,gutter,content.paddingBottom)
        }else if(vault==null && here.view==Screen.Manage){
            // Keep short menus over the Prism; a long one can still scroll.
            val space=height-p.foot-keyGap-actionHeight
            val rows=content.childCount
            val spare=space-rows*actionHeight-maxOf(rows-1,0)*dp(10)
            val pad=(axis-space).coerceIn(0,spare.coerceAtLeast(0))
            if(content.paddingTop!=pad)content.setPadding(gutter,pad,gutter,0)
        }
    }
    private fun foregroundPlate()=
        FacetGlass("Control",true,themeInk,resources.displayMetrics.density,flux=flux)
    private fun foregroundButton(label:String,action:()->Unit)=button(label,action=action).apply{
        background=foregroundPlate()
        minHeight=actionHeight
    }
    private fun fluxControls(){
        facetKey("My QR"){publicFace()}
        val row=actionHeight
        val track=FrameLayout(this).apply {background=foregroundPlate()}
        val slider=SeekBar(this).apply {
            max=Flux.entries.lastIndex
            progress=flux.ordinal
            isSaveEnabled=false
            keyProgressIncrement=1
            setPadding(dp(20),0,dp(20),0)
            val color=android.content.res.ColorStateList.valueOf(themeInk)
            progressTintList=color
            progressBackgroundTintList=android.content.res.ColorStateList.valueOf(dim.opacity(130))
            thumbTintList=color
            contentDescription="Flux: "+flux.name
            setOnSeekBarChangeListener(object:SeekBar.OnSeekBarChangeListener {
                private var dragging=false
                override fun onStartTrackingTouch(v:SeekBar){dragging=true}
                override fun onStopTrackingTouch(v:SeekBar){dragging=false;saveFlux()}
                override fun onProgressChanged(v:SeekBar,position:Int,user:Boolean){
                    if(!user || here.view!=Screen.Flux)return
                    flux=Flux.entries[position]
                    v.contentDescription="Flux: "+flux.name
                    glass.flux(flux)
                    // Replace only the paint; keep slider focus and drag state.
                    val layers=header.background as? LayerDrawable
                    (layers?.getDrawable(0) as? ChasedGlass)?.flux(flux,false)
                    track.background=foregroundPlate()
                    dock.getChildAt(0)?.background=foregroundPlate()
                    dock.invalidate()
                    if(!dragging)saveFlux() // keyboard and accessibility adjustments
                }
            })
        }
        track.addView(slider,-1,-1)
        content.put(track,h=row)
    }
    private fun saveFlux(){
        if(flux==queuedFlux)return
        val chosen=flux
        queuedFlux=chosen
        val request=++fluxSerial
        // Serialize with all other profile edits. No session work per frame.
        worker.execute {
            val fallback=runCatching{Relic.saveFlux(chosen.ordinal)}.exceptionOrNull()
                ?.let{Flux.entries[Relic.flux()]} ?: return@execute
            main.post {
                if(isDestroyed || request!=fluxSerial)return@post
                queuedFlux=fallback
                if(flux==chosen){
                    flux=fallback
                    glass.flux(fallback)
                    val offset=scroll.scrollY
                    render()
                    val serial=revision
                    scroll.doOnNextLayout{if(serial==revision)scroll.scrollTo(0,offset)}
                }
                issue("Flux not saved.")
            }
        }
    }

    private fun management(row:FacetRow){
        val own=row.arc==me.arc
        val page=here
        val available=SystemClock.uptimeMillis()+android.view.ViewConfiguration.getDoubleTapTimeout()
        facetKey(if(own)"Return to Prism" else "Show QR"){
            if(own && path.size==3 && path.first().view in listOf(Screen.Clear,Screen.List))collapse() else pop()
        }
        // Keep Pin and Block fixed even when a fourth slot is present.
        for(slot in facetMenu(row,own)){
            val key=foregroundButton(slot.label){
                if(here!==page || SystemClock.uptimeMillis()<available)return@foregroundButton
                val current=find(row.arc)
                if(current==null || current.kind!=row.kind || current.name!=row.name ||
                    current.merit!=row.merit || slot !in facetMenu(current,own)){
                    render();return@foregroundButton
                }
                when(slot.action){
                    FacetAction.Reveal -> authenticate(Vault.Crumbs)
                    FacetAction.Recover -> authenticate(Vault.Recover)
                    FacetAction.Flux -> push(Screen.Flux,row.arc)
                    FacetAction.Pin,FacetAction.Block -> {
                        val mode=slot.action.name
                        val next=if(current.merit==mode)"Align" else mode
                        change({Relic.merit(row.id,next.encodeToByteArray())}){redrawShell()}
                    }
                    FacetAction.Scale -> push(Screen.Scale,row.arc)
                    FacetAction.Sync -> work({Relic.sync(row.id)},"Sync unavailable."){}
                    FacetAction.Purge -> push(Screen.Purge,row.arc)
                    FacetAction.Shun -> change({Relic.excludeFromShell(row.id,current.info!="Excluded")}){redrawShell()}
                }
            }
            key.contentDescription=slot.label+" · "+row.name
            key.isEnabled=slot.enabled
            if(!slot.enabled)key.alpha=.52f
            content.put(key,h=actionHeight,gap=if(content.childCount==0)0 else 10)
        }
    }

    // Credential verification gates only the private workspace. Older test
    // profiles have no app password; never invent one or fall back to a tap.
    private enum class Vault { Crumbs, Recover }
    private var vault:Vault?=null
    private var vaultRequest:Vault?=null
    private var recovery:ByteArray?=null
    private var sensitiveView:TextView?=null
    private val credential=registerForActivityResult(ActivityResultContracts.StartActivityForResult()){ result->
        val requested=vaultRequest
        if(requested!=null && result.resultCode==RESULT_OK){
            // The result arrives between onStart and onResume.
            root.post {
                vaultRequest=null
                if(resumed && !isDestroyed && !isFinishing && !busy && vault==null &&
                    (state.rows.isEmpty() || (here.view==Screen.Manage && here.id==me.arc))){
                    openVault(requested)
                }else startProjection()
            }
        }else{
            vaultRequest=null
            startProjection()
        }
    }
    @Suppress("DEPRECATION")
    private fun authenticate(request:Vault){
        if(vaultRequest!=null)return
        val manager=getSystemService(KeyguardManager::class.java)
        val intent=if(manager.isDeviceSecure)manager.createConfirmDeviceCredentialIntent(
            "Enter your Secret","Use your phone lock to open "+request.name+".") else null
        if(intent==null){
            issue("Set a phone lock to use "+request.name+".")
            return
        }
        pauseProjection()
        vaultRequest=request
        try { credential.launch(intent) }
        catch(_:RuntimeException){vaultRequest=null;startProjection();issue("Phone verification unavailable.")}
    }
    private fun closeVault(){
        if(vault==null)return
        vault=null
        recovery?.fill(0);recovery=null
        sensitiveView?.text="";sensitiveView=null
        if(Build.VERSION.SDK_INT>=26)content.importantForAutofill=View.IMPORTANT_FOR_AUTOFILL_AUTO
        // Drop the capture guard only after the private views have left the frame.
        root.postOnAnimation {root.postOnAnimation {
            if(vault==null && !isDestroyed)window.clearFlags(WindowManager.LayoutParams.FLAG_SECURE)
        }}
    }
    private fun exitVault(){
        if(state.rows.isEmpty()){
            closeVault();back.isEnabled=false;welcome()
        }else render()
    }
    private fun privatePage(caption:String){
        clearIssue()
        sensitiveView?.text="";sensitiveView=null
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
        content.removeAllViews()
        scroll.scrollTo(0,0)
        facetHeading(caption,true)
        if(state.rows.isEmpty())add(button("Cancel"){exitVault()})
    }
    private fun openVault(request:Vault){
        window.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
        if(Build.VERSION.SDK_INT>=26)content.importantForAutofill=View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS
        vault=request
        glass.project(null)
        glass.shield(true)
        dock.removeAllViews();dock.setPadding(0,0,0,0)
        scroll.isFillViewport=false;content.gravity=Gravity.TOP
        content.setPadding(gutter,0,gutter,dp(10))
        back.isEnabled=true
        val token=++revision
        if(state.rows.isNotEmpty()){
            makeHeader()
            facetKey("My QR"){publicFace()}
        }
        privatePage(if(request==Vault.Crumbs)"Reveal" else "Recover")
        if(request==Vault.Recover){recoverForm();return}
        worker.execute {
            val result=runCatching{Relic.crumbs()}
            main.post {
                try {
                    if(!resumed || isDestroyed || revision!=token || vault!=Vault.Crumbs)return@post
                    result.onSuccess{showCrumbs(it)}.onFailure{exitVault();issue("Cannot open Crumbs.")}
                }finally{result.getOrNull()?.fill(0)}
            }
        }
    }
    private fun showCrumbs(bytes:ByteArray){
        label("Your Crumbs are 12 private recovery words. Anyone with them can use your identity.",15,warning)
        val words=label(bytes.decodeToString(),19,ink,true).apply {
            setLineSpacing(dp(7).toFloat(),1f)
            setPadding(dp(16),dp(14),dp(16),dp(14));background=pane()
            isSaveEnabled=false
        }
        sensitiveView=words
        val copy=button("Copy"){
            if(vault!=Vault.Crumbs || !resumed)return@button
            // This warning stays inside the secure window, not in a dialog.
            content.removeViewAt(content.childCount-1)
            label("A keyboard, clipboard history or scrcpy may copy the words to other devices. Disconnect mirroring first. Clear clipboard history after use.",15,warning)
            add(button("Copy Crumbs"){
                if(vault==Vault.Crumbs && resumed && words.text.isNotEmpty())copyPrivate(words.text)
            })
        }
        add(copy)
    }
    private fun copyPrivate(value:CharSequence){
        val clipboard=getSystemService(ClipboardManager::class.java)
        val tag="Crumbs "+System.nanoTime()
        val clip=ClipData.newPlainText(tag,value)
        clip.description.extras=android.os.PersistableBundle().apply {
            putBoolean("android.content.extra.IS_SENSITIVE",true)
        }
        try {clipboard.setPrimaryClip(clip)}
        catch(_:RuntimeException){issue("Clipboard unavailable.");return}
        main.postDelayed({
            // Never erase a later copy. Background clipboard access may be denied.
            runCatching {
                if(clipboard.primaryClipDescription?.label==tag){
                    if(Build.VERSION.SDK_INT>=28)clipboard.clearPrimaryClip()
                    else clipboard.setPrimaryClip(ClipData.newPlainText("",""))
                }
            }
        },45000)
    }
    private fun recoverForm(){
        recovery?.fill(0);recovery=null
        label("Type or paste your 12 Mowsie Crumbs. Never enter another wallet’s recovery phrase.",15)
        val input=edit("12 Crumbs").apply{
            inputType=InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            imeOptions=EditorInfo.IME_ACTION_DONE or EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
            filters=arrayOf(InputFilter.LengthFilter(256))
        }
        add(input);sensitiveView=input
        add(button("Paste"){
            val clip=getSystemService(ClipboardManager::class.java).primaryClip
            val pasted=clip?.takeIf{it.itemCount>0}?.getItemAt(0)?.text
            if(pasted.isNullOrBlank() || pasted.length>256)issue("Copy 12 words first.")
            else {input.setText(pasted.toString().replace('\n',' ').replace('\r',' '));input.setSelection(input.length())}
        })
        add(button("Check address",true){
            val b=input.text.toString().replace('\r',' ').trim().lowercase().encodeToByteArray()
            if(b.isEmpty()){issue("Enter 12 Crumbs.");return@button}
            input.text.clear()
            val token=revision
            work({
                try {Relic.inspect(b).decodeToString()}catch(t:Throwable){b.fill(0);throw t}
            },"Check your 12 Crumbs and their order."){arc->
                if(!resumed || token!=revision || vault!=Vault.Recover){b.fill(0);return@work}
                recovery=b
                previewRecovery(arc)
            }
        })
    }
    private fun previewRecovery(arc:String){
        privatePage("Recover")
        label("Check this public address",16,themeInk,true).gravity=Gravity.CENTER
        address(arc)
        if(state.rows.firstOrNull()?.arc==arc){
            recovery?.fill(0);recovery=null
            label("These Crumbs match your current Prism.")
            add(button("Return to Prism",true){exitVault()})
            return
        }
        label("A new recovery restores identity only, not past balances, Worms or signing state. Do not spend from two copies.",15,warning)
        if(state.rows.isNotEmpty())label("Your current Prism stays on this phone. Keep its Crumbs to switch back. Unsent drafts will close.")
        label("Mowsie has no separate app password.",14)
        add(button("Select Prism",true){
            val b=recovery?:return@button
            recovery=null
            val dir=folder
            work({
                try {
                    Relic.recover(dir,b,arc.encodeToByteArray(),template)
                    opened()
                }finally { b.fill(0) }
            },"Couldn’t open that Prism."){
                drafts.clear()
                enter(it)
            }
        })
        add(button("Start over"){privatePage("Recover");recoverForm()})
    }

    override fun onNewIntent(intent:Intent){
        super.onNewIntent(intent)
        acceptShare(intent)
    }
    private fun acceptShare(source:Intent){
        if(source.action!=Intent.ACTION_SEND)return
        queueImport(runCatching { FacetImport.shared(source) }.getOrNull())
    }
    private fun queueImport(input:FacetImport?){
        if(vault!=null || vaultRequest!=null || readingImage || pendingImport!=null){
            issue("Finish this step first.");return
        }
        if(input==null){issue("Choose a QR or Facet.");return}
        pendingImport=input
        readImport()
    }
    // Android delivers picker results before onResume. First launch may also
    // need a public name before there is a Prism in which to review anything.
    private fun readImport(){
        val input=pendingImport ?: return
        if(!resumed || busy || state.rows.isEmpty() || readingImage)return
        pendingImport=null
        if(vault!=null || vaultRequest!=null)return
        val page=here
        scanner?.Exit()
        readingImage=true
        val resolver=applicationContext.contentResolver
        images.execute {
            val ref=runCatching { input.read(resolver) }.getOrNull()
            main.post {
                readingImage=false
                if(isDestroyed || isFinishing || here!==page || vault!=null || vaultRequest!=null)return@post
                if(!resumed || busy){pendingImport=input;return@post}
                if(ref==null){
                    issue("Couldn’t read this Facet.")
                    scanner?.Enter(false)
                    content.invalidate()
                }else review(ref)
            }
        }
    }
    private fun review(ref:ScanIdentity){
        val known=find(ref.PublicKey)
        // Avoid immediately reopening a dismissed QR still in the lens.
        if(here.view==Screen.Scan)here.dismissed=ref.PublicKey
        // No import channel etches a new Facet or grants a Worm Scale.
        if(known!=null && !known.blocked && ref.matches(known))push(Screen.QR,known.arc)
        else push(Screen.Review,ref=ref)
    }
    private fun receive(){
        val lens=ScanPage(this,flux,here.dismissed){resumed && !readingImage && here.view==Screen.Scan && !isFinishing}
        scanner=lens
        lens.onFirstFrame={flash(lens)}
        val input=edit("Public text")
        fun recognize(ref:ScanIdentity){
            if(scanner!==lens || !resumed || busy || readingImage || here.view!=Screen.Scan)return
            review(ref)
        }
        lens.OnRecognized=::recognize
        lens.OnPickImage={
            if(scanner===lens && resumed && !busy && !readingImage){
                runCatching { chooseQr.launch("image/*") }.onFailure { issue("No image picker available.") }
            }
        }
        val side=dp(278)
        content.addView(lens,LinearLayout.LayoutParams(side,side).apply{
            gravity=Gravity.CENTER_HORIZONTAL;topMargin=dp(54)
        })
        projectWindow(lens)
        val paste=foregroundButton("Paste"){
            queueImport(runCatching {
                FacetImport.clip(getSystemService(ClipboardManager::class.java).primaryClip)
            }.getOrNull())
        }
        content.put(paste,h=actionHeight,gap=10)
        facetKey("Return to Prism"){pop()}
        // Keep manual entry available on a hold without a second permanent bar.
        limitInput(input,TextBudget.REFERENCE)
        input.visibility=View.GONE
        add(input)
        paste.setOnLongClickListener {
            if(!resumed || busy)return@setOnLongClickListener false
            input.visibility=View.VISIBLE
            input.requestFocus()
            input.post {getSystemService(InputMethodManager::class.java).showSoftInput(input,0)}
            true
        }
        paste.contentDescription="Paste. Hold for manual entry."
        input.doAfterTextChanged{
            val value=it?.toString()?.trim().orEmpty()
            if(value.substringAfterLast(':',"").length!=64)return@doAfterTextChanged
            val ref=ScanProtocol.Recognize(value) ?: return@doAfterTextChanged
            // Let the IME finish its replacement before detaching this editor.
            input.post{if(input.text.toString().trim()==value)recognize(ref)}
        }
        lens.Enter()
    }
    private fun rename(){
        title("Public name")
        val name=bounded("Name",initial=me.name).apply{setTextColor(themeInk)}
        label("Your Arc stays the same.",14)
        facetKey("Save name"){
            val b=name.bytes()
            if(b.isEmpty())issue("Choose a name.")
            else change({Relic.rename(b)}){pop()}
        }
    }

    private fun balance(units:Long)=text(group(units),17,themeInk,true).apply{
        textDirection=View.TEXT_DIRECTION_LTR
    }
    private fun group(value:Long)=SaltInput.group(value)
    private val order=compareBy<FacetRow>{when(it.merit){"Pin"->0;"Block"->2;else->1}}
        .thenBy{it.name.lowercase()}
    private fun listAction(caption:String,action:()->Unit){
        rail.put(foregroundButton(caption,action),h=actionHeight)
    }
    // Keep the keyboard and a scrollable form above a single row of actions.
    private fun formActions(caption:String,commit:()->Unit){
        val ready=SystemClock.uptimeMillis()+android.view.ViewConfiguration.getDoubleTapTimeout()
        rail.put(foregroundButton(caption){
            if(SystemClock.uptimeMillis()>=ready)commit()
        },h=actionHeight)
    }
    private fun symbol(row:FacetRow)=FacetButton(this,if(row.blocked)dim else themeInk,row.merit=="Pin").apply {
        val status=when(row.merit){"Pin"->"pinned";"Block"->"blocked";else->"neutral"}
        hit(row.name+" Facet, "+status){push(Screen.QR,row.arc)}
    }
    private fun facetGlass(kind:String,detail:Boolean=false,bubble:Boolean=false,own:Boolean=false)=
        FacetGlass(kind,detail,themeInk,resources.displayMetrics.density,bubble,own,flux).also(glass.tabs::add)

    // Reserve two lines even with no preview. A missing line never moves
    // the title down; larger fonts still expand the common row height.
    private val rowBody by lazy {
        maxOf(dp(58),text("",18,ink,true).lineHeight+text("",15).lineHeight+dp(16))
    }
    private val medium by lazy { Typeface.create("sans-serif-medium",Typeface.NORMAL) }
    private fun facetBar(row:FacetRow,detail:Boolean,kind:String=row.kind,mark:View=symbol(row))=strip().apply{
        background=if(detail)FacetGlass(kind,true,themeInk,resources.displayMetrics.density,flux=flux)
            else facetGlass(kind)
        setPadding(0,dp(5),cardEnd,dp(5))
        if(row.blocked && flux!=Flux.Off)alpha=.6f
        put(mark,iconSlot,rowBody)
    }
    private fun facetBody()=column().apply {
        setPadding(dp(3),dp(7),dp(7),dp(4))
        gravity=Gravity.TOP
        minimumHeight=rowBody
    }
    private fun LinearLayout.inscription(item:Etching,color:Int){
        val amount=item.kind=="Field" && item.line!=null
        val row=strip()
        row.flex(text(item.name,18,color,true).apply{
            maxLines=1;ellipsize=TextUtils.TruncateAt.END;includeFontPadding=false
        })
        row.put(text(item.kind,18,themeInk).apply{
            typeface=medium;includeFontPadding=false
            maxLines=1;ellipsize=TextUtils.TruncateAt.END
            setPaddingRelative(dp(6),0,0,0)
        },-2)
        put(row)
        val line=item.line ?: return
        val second=text(line,15,if(amount)themeInk else ink,bold=amount).apply{
            maxLines=1;ellipsize=TextUtils.TruncateAt.END;includeFontPadding=false
            if(amount){
                gravity=Gravity.END
                textDirection=View.TEXT_DIRECTION_LTR
                TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,12,15,1,
                    android.util.TypedValue.COMPLEX_UNIT_SP)
            }
        }
        if(amount && item.memo!=null){
            // Measure the complete amount first. Only the remaining width
            // belongs to the memo, including its clear space on the right.
            put(strip().apply{
                isBaselineAligned=false
                flex(text(item.memo,15,ink).apply{
                    maxLines=1;ellipsize=TextUtils.TruncateAt.END;includeFontPadding=false
                    setPaddingRelative(0,0,dp(12),0)
                })
                put(second,-2)
            },gap=2)
        }else put(second,gap=2)
    }
    private fun card(row:FacetRow,detail:Boolean=false,showAddress:Boolean=false,pick:(()->Unit)?=null){
        val bar=facetBar(row,detail)
        val body=facetBody().apply{
            val preview=if(row.kind=="Worm" && !row.blocked)state.wormPreview(row.arc) else null
            val item=row.pane(preview)
            inscription(item,nameInk(row))
            // Keep an address available for disambiguating identical names.
            if(row.person && (showAddress || detail))put(keyLabel(row.arc))
            val address=if(showAddress)" "+row.shortArc else ""
            val amount=if(row.kind=="Field")item.line.orEmpty() else ""
            hit(("Open "+row.name+", "+row.kind+address+" "+amount).trimEnd()){
                when {
                    row.blocked -> push(Screen.QR,row.arc)
                    pick!=null -> pick()
                    here.view==Screen.Object && here.id==row.arc -> push(Screen.QR,row.arc)
                    else -> select(row)
                }
            }
        }
        bar.flex(body,if(detail || showAddress)-2 else rowBody)
        if(!detail){add(bar);return}
        // Swallow taps in the gaps between title controls, not on a
        // shared Facet that happens to be scrolling underneath.
        bar.setOnTouchListener { _,_->true }
        stage.setPadding(gutter,0,gutter,0)
        stage.put(bar)
    }
    private fun senderLine(name:String)=text(name,14,ink,true).apply{
        maxLines=1;ellipsize=TextUtils.TruncateAt.END;includeFontPadding=false
    }
    // Even a shared Facet sits in the glass of its enclosing conversation.
    // The attachment kind determines its name, review and QR, never the socket.
    private fun messageGlass(worm:Boolean,own:Boolean,compact:Boolean=false):FacetGlass{
        val kind=if(worm)"Worm" else "Quark"
        // Removable composer drafts must not accumulate in the animation list.
        if(compact)return FacetGlass(kind,false,themeInk,resources.displayMetrics.density,true,own,flux)
        return facetGlass(kind,bubble=true,own=own)
    }
    private fun event(item:TailRow,sender:String,own:Boolean,source:FacetRow){
        val (amount,body)=item.messageLines(source)
        add(column().apply {
            background=messageGlass(source.kind=="Worm",own)
            minimumHeight=rowBody+2*dp(5)
            gravity=Gravity.TOP
            setPadding(dp(16),dp(12),dp(16),dp(12))
            val author=senderLine(sender).apply{if(own)setTextColor(themeInk)}
            if(amount==null)put(author) else put(strip().apply {
                gravity=Gravity.TOP
                // Let an exceptionally long currency wrap on the right rather
                // than hiding the quantity or pushing the sender off the row.
                put(author,0,weight=.4f)
                put(text(amount,14,themeInk,true).apply{
                    gravity=Gravity.END
                    includeFontPadding=false
                    textDirection=View.TEXT_DIRECTION_LTR
                    setPaddingRelative(dp(6),0,0,0)
                },0,weight=.6f)
            })
            if(body.isNotBlank())put(text(body,17,ink),gap=3)
        })
    }
    private fun reviewShared(ref:ScanIdentity){
        val known=find(ref.PublicKey)
        if(known!=null && !known.blocked && ref.matches(known))push(Screen.QR,known.arc)
        else push(Screen.Shared,ref=ref)
    }
    private fun tailCard(t:TailRow,source:FacetRow,known:FacetRow?){
        val item=t.pane(source,known)
        // The left key reviews the shared Facet. The body always returns to
        // the originating conversation, without following a link on receipt.
        val ref=t.facet?.takeIf{t.kind=="Facet"}
        val mark=if(ref==null)symbol(source) else FacetButton(this,
            if(known?.blocked==true)dim else themeInk,known?.merit=="Pin").apply{
            hit("Review "+item.kind+" "+item.name){reviewShared(ref)}
        }
        val bar=facetBar(source,false,item.kind,mark)
        if(t.kind=="Scale" && t in arrivingScales){
            bar.foreground=MoltenCorona(MoltenCorona.Mode.Scale,resources.displayMetrics.density){
                if(effects()){arrivingScales.remove(t);true} else false
            }
        }
        val body=facetBody()
        body.inscription(item,if(ref==null)nameInk(source) else known?.let(::nameInk)?:ink)
        val spoken=if(item.kind=="Scale")t.preview(source) else item.line
        body.hit(listOfNotNull(item.name,item.kind,spoken,item.memo,"Open "+source.name).joinToString(", ")){select(source)}
        bar.flex(body,rowBody)
        add(bar)
    }
    private fun activityFor(sender:String?=null){
        val map=state.rows.associateBy{it.arc}
        var displayed=0
        for(t in state.feed){
            if(sender!=null && t.sender!=sender)continue
            val row=map[t.arc]?:continue
            if(row.blocked)continue
            // Worm prefixes can associate local activity, not authenticate a writer.
            tailCard(t,row,t.facet?.let{map[it.PublicKey]?.takeIf(it::matches)})
            displayed++
        }
        if(displayed==0)label(if(sender==null)"Nothing etched yet. Open Worms or Quarks to start." else
            "No associated Tails on this phone.")
    }
    private fun nameInk(row:FacetRow):Int=when{
        row.blocked -> dim
        row.arc==me.arc -> themeInk
        row.kind!="Scribe" -> ink
        // Same 256-hue wheel as desktop Canvas::PutScribe.
        else -> androidx.core.graphics.ColorUtils.blendARGB(
            Color.HSVToColor(floatArrayOf(row.arc.take(2).toInt(16)*360f/256f,.69f,.88f)),ink,.33f)
    }

    private fun moveScribe(arc:String,inside:Boolean){
        val row=find(arc)?:return
        if(row.kind!="Scribe" || row.blocked || row.info=="Excluded" || busy || !resumed)return
        val reserve=state.shell.action(arc,inside)?:return
        change({Relic.reserve(row.id,reserve)}){redrawShell()}
    }

    private fun scribeCard(row:FacetRow):View{
        val card=facetBar(row,false)
        val status=state.shell.status(row)
        val body=facetBody().apply {
            inscription(Etching(row.name,"Scribe",status),if(row.info=="Excluded")dim else nameInk(row))
            hit("Open "+row.name+", "+status){push(Screen.QR,row.arc)}
        }
        card.flex(body,rowBody)
        if(!row.blocked && row.info!="Excluded"){
            val chosen=state.shell.reserved(row.arc)
            val action=if(chosen)"Release "+row.name+" and keep pinned" else "Choose "+row.name+" for Shell"
            shellDrag?.bind(body,card,row.arc,action,chosen)
        }
        return card
    }

    private fun redrawShell(){
        val offset=scroll.scrollY
        render()
        val token=revision
        scroll.doOnNextLayout{if(token==revision)scroll.scrollTo(0,offset)}
    }

    // The title and controls occupy the same row. Keep the deadline across
    // asynchronous snapshots but never carry it to another screen.
    private fun shellTitle(shell:ShellState):View {
        val frame=FrameLayout(this)
        val title=text("Shell",18,themeInk,true).apply{
            gravity=Gravity.CENTER
            background=ScribeWings(themeInk,resources.displayMetrics.density)
        }
        val controls=strip()
        val number=text(shell.capacity.toString(),18,themeInk,true).apply{gravity=Gravity.CENTER}
        fun adjusting(show:Boolean,animate:Boolean){
            val front=if(show)controls else title
            val back=if(show)title else controls
            front.animate().cancel();back.animate().cancel()
            front.bringToFront()
            front.visibility=View.VISIBLE
            front.importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_AUTO
            back.importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
            if(animate){
                front.animate().alpha(1f).setDuration(180).start()
                back.animate().alpha(0f).setDuration(180).withEndAction{back.visibility=View.INVISIBLE}.start()
            }else{
                front.alpha=1f;back.alpha=0f;back.visibility=View.INVISIBLE
            }
        }
        val hide=Runnable{
            if(frame.isAttachedToWindow && adjustUntil<=SystemClock.uptimeMillis()){
                adjustUntil=0L
                adjusting(false,true)
            }
        }
        fun renew(){
            adjustUntil=SystemClock.uptimeMillis()+2000
            frame.removeCallbacks(hide)
            frame.postDelayed(hide,2000)
        }
        fun resize(delta:Int,description:String)=button(if(delta<0)"‹" else "›"){
            renew()
            change({Relic.resizeShell(shell.capacity+delta)}){redrawShell()}
        }.apply{
            contentDescription=description
            isEnabled=if(delta<0)shell.capacity>maxOf(1,shell.seats.values.count{it}) else shell.capacity<10
            if(!isEnabled)alpha=.35f
            background=null;textSize=25f
        }
        title.hit("Adjust Shell"){renew();adjusting(true,true)}
        number.hit("Shell capacity "+shell.capacity){
            frame.removeCallbacks(hide);adjustUntil=0L;adjusting(false,true)
        }
        controls.put(resize(-1,"Fewer Shell seats"),iconSlot,dp(49))
        controls.flex(number,dp(49))
        controls.put(resize(1,"More Shell seats"),iconSlot,dp(49))
        frame.addView(controls,-1,dp(49))
        frame.addView(title,-1,dp(49))
        val left=adjustUntil-SystemClock.uptimeMillis()
        adjusting(left>0,false)
        if(left>0)frame.postDelayed(hide,left)
        return frame
    }

    private fun scribeShell(list:List<FacetRow>){
        val shell=state.shell
        val inside=column().apply{
            background=facetGlass("Shell")
            foreground=android.graphics.drawable.StateListDrawable().apply{
                addState(intArrayOf(android.R.attr.state_activated),GradientDrawable().apply{
                    cornerRadius=dp(15).toFloat()
                    setStroke(dp(1),themeInk.opacity(184))
                })
            }
            setPadding(dp(8),0,dp(8),dp(8))
        }
        val page=here
        shellDrag=ShellDrag(history,scroll,inside,rail,{resumed && !busy && page===here && scribes},::moveScribe)
        // A full Shell still needs a reachable release zone below the last seat.
        content.setPadding(gutter,content.paddingTop,gutter,dp(64))
        inside.put(shellTitle(shell))
        if(shell.count==0)inside.put(text("Drag a Scribe here",15,dim).apply{gravity=Gravity.CENTER},-1,dp(44))
        list.filter{it.arc in shell.seats}.sortedByDescending{shell.reserved(it.arc)}
            .forEach{inside.put(scribeCard(it),gap=4)}
        add(inside)
        for(s in state.stock)add(button("Pin "+s.name){
            change({Relic.pinDefault(s.arc.encodeToByteArray())}){redrawShell()}
        },gap=6)
        list.filter{it.arc !in shell.seats}.sortedBy{
            when {it.blocked -> 2; it.info=="Excluded" -> 1; else -> 0}
        }.forEach{add(scribeCard(it),gap=8)}
    }

    private fun listing(){
        when(tab){
            Tab.Etching -> activityFor()
            Tab.Mowsies -> {
                val list=state.rows.filter{it.person && (!scribes || it.kind=="Scribe")}.sortedWith(order)
                rail.put(foregroundButton("Scribes"){scribes=!scribes;render()}.apply{
                    isSelected=scribes
                    if(scribes)foreground=ScribeWings(themeInk,resources.displayMetrics.density)
                },h=actionHeight)
                if(scribes)scribeShell(list) else {
                    if(list.isEmpty())label("Tap the Prism to scan or paste a Mowsie.")
                    list.forEach{card(it)}
                }
            }
            Tab.Quarks -> {
                listAction("Genesis"){push(Screen.Genesis)}
                state.rows.filter{it.kind=="Field"}.sortedWith(order).forEach{card(it)}
            }
            Tab.Worms -> {
                listAction("Spawn"){push(Screen.Spawn)}
                state.rows.filter{it.kind=="Worm"}.sortedWith(order).forEach{card(it)}
            }
        }
    }
    private fun creation(field:Boolean){
        val name=bounded(if(field)"Field name" else "Worm name")
        val unit=if(field)bounded("Currency name · Salt by default") else null
        val supply=if(field)saltEditor("Total supply").also{add(it)} else null
        label(if(field)"Genesis projects to your Shell if a route is available."
            else "Encrypted Worm heads can be shared with peers.",14)
        formActions(if(field)"Create Field" else "Spawn Worm"){
            val n=name.bytes()
            if(n.isEmpty()){issue("Choose a name.");return@formActions}
            val c=unit?.text?.toString()?.trim()?.ifBlank{"Salt"}?.encodeToByteArray()
            val total=supply?.let{SaltInput.parse(it.text)}?:0L
            if(field && total==0L){issue("Check the supply.");return@formActions}
            change({ if(c==null)Relic.worm(n) else Relic.field(n,c,total) }){ id->
                select(find(id)!!)
            }
        }
    }
    private fun details(row:FacetRow,returnY:Int?=null){
        if(row.blocked){card(row);return}
        card(row,detail=true)
        if(row.person){
            activityFor(row.arc)
            return
        }
        val worm=row.kind=="Worm"
        if(row.needsScale){
            label("You need a Scale to view this Worm.",16).gravity=Gravity.CENTER
            return
        }
        if(!worm && row.held==null){
            label("Public reference only. No Singularity or balance has been received.",15)
            return
        }
        val serial=revision
        worker.execute{
            val messages=runCatching{Relic.history(row)}
            main.post{
                if(serial!=revision || isDestroyed)return@post
                messages.onSuccess{items->
                    if(items.isEmpty())label("No Tails yet.")
                    else for((name,item) in items){
                        val own=item.sender==me.arc
                        val ref=item.facet
                        if(ref==null || item.kind=="Quark")event(item,name,own,row)
                        if(ref!=null)add(sharedCard(ref,worm,own=own),if(item.kind=="Quark")3 else 10)
                    }
                    scroll.doOnNextLayout { if(serial==revision)scroll.scrollTo(0,returnY?:content.height) }
                }.onFailure{label("Unable to load Tails.")}
            }
        }
        if(row.purging)label("Requesting a replacement Singularity…") else composer(row,worm)
    }
    private fun draft(row:FacetRow)=drafts.getOrPut(row.arc){Draft()}
    /** Public Facets can be inspected here but never followed merely by arriving. */
    private fun sharedCard(ref:ScanIdentity,worm:Boolean,compact:Boolean=false,
                           own:Boolean=false):LinearLayout {
        val known=find(ref.PublicKey)?.takeIf(ref::matches)
        val inactive=known?.blocked==true
        val color=if(inactive)dim else themeInk
        return strip().apply{
            val kind=ref.label(known)
            val tone=when{
                inactive -> dim
                ref.PublicKey==me.arc -> themeInk
                known?.kind=="Scribe" -> nameInk(known)
                own -> sentInk(themeInk)
                else -> ink
            }
            background=messageGlass(worm,own,compact)
            setPadding(0,dp(5),cardEnd,dp(5))
            put(FacetButton(context,color,known?.merit=="Pin"),iconSlot,dp(48))
            if(compact){
                flex(text(ref.Name,16,tone,true).apply{
                    gravity=Gravity.CENTER_VERTICAL
                    TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,12,16,1,
                        android.util.TypedValue.COMPLEX_UNIT_SP)
                    maxLines=2
                },dp(48))
            }else{
                flex(facetBody().apply{inscription(Etching(ref.Name,"Facet"),tone)},rowBody)
            }
            hit("Review "+kind+" "+ref.Name){reviewShared(ref)}
        }
    }
    private fun pasteFeed(input:EditText){
        // User gesture only. Our QR clip carries canonical text alongside its PNG.
        // Do not fetch URIs or import clips marked private by this app or the OS.
        val board=getSystemService(ClipboardManager::class.java)
        val clip=runCatching{board.primaryClip}.getOrNull()
        if(clip==null || clip.itemCount==0){issue("Clipboard empty.");return}
        if(clip.description.extras?.getBoolean("android.content.extra.IS_SENSITIVE",false)==true ||
            clip.description.label?.toString()?.startsWith("Crumbs ")==true){
            issue("Private text can’t be shared.");return
        }
        val pasted=clip.getItemAt(0).text
        if(pasted.isNullOrBlank()){issue("Paste text or a Facet.");return}
        if(pasted.length>TextBudget.WORM)return
        val from=minOf(input.selectionStart,input.selectionEnd).coerceAtLeast(0)
        val to=maxOf(input.selectionStart,input.selectionEnd).coerceAtLeast(from)
        val value=pasted.toString()
        if(input.length()!=to-from && ScanProtocol.Recognize(value)!=null){
            issue("Clear the message first.");return
        }
        input.text.replace(from,to,value)
    }
    private fun feedReference(value:String):ScanIdentity? {
        val text=value.trim()
        if(!text.startsWith("Field:") && !text.startsWith("Mowsie:") && !text.startsWith("Worm:"))return null
        return ScanProtocol.Recognize(text)
    }
    private fun composer(row:FacetRow,worm:Boolean){
        val d=draft(row)
        val recipient=if(worm)null else find(d.recipient)?.takeIf{it.person && !it.blocked}
        if(!worm && recipient==null){
            rail.put(foregroundButton("Recipient"){push(Screen.Recipient,row.arc)},h=actionHeight)
            return
        }
        // Mirror facetBar: two lines of text share one standard pane with
        // the full-height action in the opposite icon slot.
        val bar=strip().apply{
            background=foregroundPlate()
            setPadding(cardEnd,dp(5),0,dp(5))
        }
        val writing=column()
        bar.flex(writing,rowBody)
        rail.put(bar,h=actionHeight)
        val drawn=revision
        var limit=if(worm)TextBudget.WORM else TextBudget.GLUON
        val payment=recipient?.let{target->
            worker.execute{
                val bytes=Relic.memoLimit(row.id,target.id)
                main.post{if(!isDestroyed && drawn==revision)limit=bytes}
            }
            val line=strip().apply{
                isBaselineAligned=false
                setPaddingRelative(dp(12),0,dp(6),0)
            }
            line.put(senderLine(target.name).apply{
                gravity=Gravity.START or Gravity.CENTER_VERTICAL
                hit("Change recipient or discard Quark: "+target.name){push(Screen.Recipient,row.arc)}
            },0,-1,.40f)
            val amount=d.preview(row.currency)
            line.put(text(amount,14,themeInk,true).apply{
                gravity=Gravity.END or Gravity.CENTER_VERTICAL
                textDirection=View.TEXT_DIRECTION_LTR
                includeFontPadding=false
                maxLines=1;ellipsize=TextUtils.TruncateAt.END
                setPaddingRelative(dp(4),0,0,0)
                TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,11,14,1,
                    android.util.TypedValue.COMPLEX_UNIT_SP)
                hit("Change amount: "+amount){push(Screen.Amount,row.arc)}
            },0,-1,.60f)
            writing.put(line,h=rowBody/2)
            d.amount?.let{QuarkSelection(row,target,it)}
        }
        val input=edit(if(worm)"Feed…" else "Message…",feed=true).apply {
            setOnLongClickListener {
                if(length()!=0)false else {pasteFeed(this);true}
            }
            ViewCompat.addAccessibilityAction(this,"Paste"){_,_->pasteFeed(this);true}
            // Feed wraps and scrolls within its fixed slot. A memo scrolls
            // horizontally below the two editable payment controls.
            setSingleLine(!worm)
            setHorizontallyScrolling(!worm)
            textSize=17f
            includeFontPadding=false
            gravity=Gravity.CENTER_VERTICAL or Gravity.START
            background=null
            setHintTextColor(themeInk)
            minHeight=0
            setPaddingRelative(dp(12),0,dp(4),0)
            if(payment!=null){
                setRawInputType(InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS)
                imeOptions=EditorInfo.IME_ACTION_SEND
            }else imeOptions=EditorInfo.IME_ACTION_NONE
            setText(d.body)
            setSelection(length())
        }
        // Reject over-budget edits atomically; never cut a UTF-8 character
        // or silently truncate an existing draft when the recipient changes.
        input.filters=input.filters+InputFilter { src,start,end,dest,from,to ->
            when{
                start==end -> null
                TextBudget.fits(dest,from,to,src,start,end,limit) -> null
                from==0 && to==dest.length && end-start<=TextBudget.WORM &&
                    feedReference(src.subSequence(start,end).toString())!=null -> null
                else -> dest.subSequence(from,to)
            }
        }
        val guard=android.view.ViewConfiguration.getDoubleTapTimeout().toLong()
        var sendAfter=if(worm)0L else SystemClock.uptimeMillis()+guard
        val slot=FrameLayout(this).apply {addView(input,-1,-1)}
        val action=FacetButton(this,themeInk,true,send=true)
        var attachment:ScanIdentity?=null
        fun submit(){
            if(!worm && payment==null)return
            if(!resumed || busy || drawn!=revision || drafts[row.arc]!==d ||
                !action.isAttachedToWindow || !action.hasWindowFocus() || SystemClock.uptimeMillis()<sendAfter)return
            clearIssue()
            val body=attachment?.Text?:d.body
            if(payment!=null){
                if(!d.matches(payment))return
                val problem=payment.unavailable(state,routed)
                if(problem!=null)issue(problem) else sendQuark(payment,body.encodeToByteArray())
            }else if(body.isNotBlank()){
                work({
                    Relic.note(row.id,body.encodeToByteArray())
                    runCatching {Relic.snapshot()}
                },"Couldn’t add to this Worm."){ updated->
                    updated.onSuccess{state=it}
                    if(d.body==body || attachment?.Text==body)d.body=""
                    render()
                }
            }
        }
        // A Quark can have an empty memo. Its only projection control is
        // always on the right; Android's text menu still supports Paste.
        fun preview(value:String){
            val ref=feedReference(value)
            action.isEnabled=if(worm)value.isNotBlank() else payment!=null
            action.alpha=if(action.isEnabled)1f else .38f
            action.contentDescription=when{
                worm && value.isBlank() -> "Enter a message or hold Feed to paste"
                worm -> "Send to "+row.name
                payment==null -> "Choose an amount to send"
                else -> "Send Quark: "+group(payment.units)+" "+row.currency+" to "+payment.recipient.name
            }
            if(ref==attachment)return
            attachment=ref
            if(slot.childCount>1)slot.removeViewAt(1)
            input.visibility=if(ref==null)View.VISIBLE else View.GONE
            if(ref!=null){
                getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
                val card=if(worm)sharedCard(ref,true,compact=true) else strip().apply{
                    setPaddingRelative(dp(12),0,0,0)
                    flex(text(ref.Name,15,ink,true).apply{
                        maxLines=1;ellipsize=TextUtils.TruncateAt.END
                        gravity=Gravity.CENTER_VERTICAL
                    },-1)
                    hit("Review "+ref.Name){reviewShared(ref)}
                }
                card.put(FacetButton(this@RelicPanel,themeInk,false,minus=true).apply {
                    hit("Remove Facet"){sendAfter=SystemClock.uptimeMillis()+guard;input.text.clear()}
                },dp(48),-1)
                slot.addView(card,-1,-1)
            }
        }
        input.setOnFocusChangeListener{_,focus->
            if(focus)scroll.postDelayed({if(input.hasFocus())scroll.scrollTo(0,content.height)},280)
        }
        input.doAfterTextChanged{d.body=it.toString();preview(d.body)}
        if(payment!=null)input.setOnEditorActionListener{editor,code,key->
            if(submitsQuark(code,key) && editor.hasFocus() && editor.isShown && attachment==null)submit()
            true
        }
        action.hit {submit()}
        preview(d.body)
        writing.put(slot,h=0,weight=1f)
        bar.put(action,iconSlot,rowBody)
    }
    private fun sendQuark(payment:QuarkSelection,memo:ByteArray){
        work({
            payment.send(memo)
            // A failed refresh after admission must not leave a payable draft.
            runCatching { Relic.snapshot() }
        },"Check Etching before retrying."){ updated ->
            drafts.remove(payment.field.arc)
            updated.onSuccess{state=it}
            find(payment.field.arc)?.let{select(it)} ?: home(Tab.Quarks)
            if(updated.isFailure)issue("Check Etching before sending again.")
        }
    }
    private fun pick(row:FacetRow) {
        val scale=here.view==Screen.Scale
        title(if(scale)"Scale "+row.name else "Recipient")
        val page=here
        // The opening tap must never also authorize a Scale on the next screen.
        val ready=SystemClock.uptimeMillis()+android.view.ViewConfiguration.getDoubleTapTimeout()
        val list=state.rows.filter{it.person && !it.blocked}.sortedWith(order)
        if(list.isEmpty())label("Tap the Prism to add a Mowsie first.")
        // A shared name must still be distinguishable before choosing a recipient.
        val names=list.groupingBy{it.name.lowercase()}.eachCount()
        list.forEach{target->card(target,showAddress=names[target.name.lowercase()]!=1){
            if(here!==page)return@card
            if(!scale){
                draft(row).choose(target.arc)
                pop()
            }else if(SystemClock.uptimeMillis()>=ready){
                val current=find(target.arc)
                if(current==null || current.blocked || !current.person || current.name!=target.name ||
                    find(row.arc)?.let{it.needsScale || it.blocked}!=false){
                    render();issue("Choose another recipient.")
                }else if(!routed)issue("No Scribe available.")
                else work({
                    Relic.scale(row.id,target.id)
                    runCatching {Relic.snapshot()}
                },"Couldn’t share the Scale."){updated->
                    updated.onSuccess{state=it}
                    pop()
                }
            }
        }}
        if(!scale && draft(row).recipient.isNotEmpty()){
            rail.put(foregroundButton("Discard Quark"){
                if(here===page && SystemClock.uptimeMillis()>=ready){
                    drafts.remove(row.arc)
                    pop()
                }
            }.apply{setTextColor(warning)},h=actionHeight)
        }
        if(scale)rail.put(foregroundButton("Cancel"){pop()},h=actionHeight)
    }
    private fun amount(row:FacetRow){
        title("Amount")
        label(row.currency,17,ink,true)
        add(balance(row.held?:0L),2)
        val d=draft(row)
        val n=saltEditor("Amount",d.amount);add(n)
        formActions("Use Amount"){
            val v=SaltInput.parse(n.text)?:0L
            if(v<=0 || v>(row.held?:0))issue("Check the amount.")
            else {d.amount=v;pop()}
        }
        if(d.amount!=null)add(button("Clear amount"){d.amount=null;pop()})
        n.post { if(n.isAttachedToWindow){n.requestFocus();n.selectAll();getSystemService(InputMethodManager::class.java).showSoftInput(n,0)} }
    }
    private fun purge(row:FacetRow){
        title("Purge "+row.name)
        val from=row.continuum.toIntOrNull()
        if(row.purging)label("Requesting a replacement Singularity…",16).gravity=Gravity.CENTER
        else if(from==null || row.blocked)label("Field unavailable.")
        else {
            val next=(from/10+1)*10
            if(next>65535)label("Continuum limit reached.")
            else {
                label("Continuum "+group(from.toLong())+" → "+group(next.toLong())+" of 65,535",18,themeInk,true)
                    .gravity=Gravity.CENTER
                label("Your Prism will request a replacement Singularity from your current Scribes. Your Continuum advances on acceptance.",16,ink)
                    .gravity=Gravity.CENTER
                val page=here
                val confirm=button("Purge"){
                    if(here!==page)return@button
                    if(!routed)issue("No Scribe available.")
                    else change({Relic.purge(row.id,from)}){pop()}
                }
                confirm.isEnabled=false
                confirm.postDelayed({confirm.isEnabled=true},android.view.ViewConfiguration.getDoubleTapTimeout().toLong())
                add(confirm)
            }
        }
        add(button(if(row.purging)"Back" else "Cancel"){pop()})
    }

    // enter() may finish before or after onResume. Only one foreground
    // poll chain owns the native socket. Reopening never changes tabs.
    private fun startProjection(){
        if(!resumed || isDestroyed || isFinishing || vault!=null || vaultRequest!=null ||
           state.rows.isEmpty() || link.isNotEmpty())return
        link="seeking"
        main.post(pump)
    }
    private var generation=0
    private val pump=object:Runnable {
        override fun run(){
            if(link.isEmpty() || isDestroyed)return
            if(busy || !resumed){main.postDelayed(this,300);return}
            val token=generation
            val version=revision
            worker.execute{
                val result=runCatching {Triple(Relic.poll().decodeToString(),Relic.snapshot(),Relic.lights())}
                main.post {
                    if(isDestroyed || generation!=token || link.isEmpty())return@post
                    result.onFailure {
                        // Never replay a send. Retry only the foreground receive loop.
                        pauseProjection()
                        main.postDelayed({startProjection()},2000)
                    }
                    result.onSuccess { (next,projection,events) ->
                        glass.traffic(events)
                        if(!busy && shellDrag?.active!=true && version==revision && (projection!=state || next!=link)){
                            link=next;state=projection
                            if(here.view in listOf(Screen.List,Screen.Object,Screen.Purge)
                                && !content.hasFocus() && !dock.hasFocus() && !rail.hasFocus()){
                                val offset=scroll.scrollY
                                render()
                                scroll.post {scroll.scrollTo(0,offset)}
                            }
                        }
                        main.postDelayed(this,350)
                    }
                }
            }
        }
    }
    private fun pauseProjection(){
        if(link.isEmpty())return
        generation++;link=""
        main.removeCallbacks(pump)
        worker.execute {runCatching{Relic.pauseProjection()}.onFailure{
            main.post {if(!isDestroyed)issue("Couldn’t save changes.")}
        }}
    }
    override fun onPause(){
        shellDrag?.cancel()
        if(here.view==Screen.Flux)saveFlux()
        resumed=false
        if(vault!=null)exitVault()
        workspace.foreground=null
        glass.active(false);scanner?.Exit();super.onPause()
    }
    override fun onDestroy(){
        closeVault()
        super.onDestroy()
    }
    override fun onStop(){
        pauseProjection()
        super.onStop()
    }
    override fun onResume(){
        super.onResume();resumed=true;glass.active(true)
        dock.invalidate()
        if(glass.code!=null)content.invalidate()
        readImport()
        if(!readingImage)scanner?.Enter(false)
        startProjection()
    }
    override fun onRequestPermissionsResult(code:Int,perms:Array<out String>,grants:IntArray){
        super.onRequestPermissionsResult(code,perms,grants)
        if(code==ScanPage.PermissionCode)scanner?.PermissionResult(grants.firstOrNull()==PackageManager.PERMISSION_GRANTED)
    }
}
