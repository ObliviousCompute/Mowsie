package com.mowsie.app

import android.app.KeyguardManager
import android.os.Build
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import androidx.activity.result.contract.ActivityResultContracts
import android.content.ClipData
import android.content.ClipboardManager
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.InsetDrawable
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
        val ink = 0xfff1f6ff.toInt()
        val dim = 0xffafc5dc.toInt()
        val dark = 0xff0b192b.toInt()
        val blue = 0xcc1a3049.toInt()
        val warning = 0xffffac97.toInt()
    }
    private enum class Tab { Tails, Mowsies, Quarks, Worms }
    private enum class Screen { List, Clear, Object, QR, Flux, Rename, Scan, Review, Shared, Genesis, Spawn,
        Recipient, Amount, Scale, Purge }
    private class Location(val view:Screen,val id:String="",val ref:ScanIdentity?=null){
        var offset=0
        var form:List<Pair<String,Int>> = emptyList()
    }
    private data class Draft(var recipient: String = "",var amount: Long? = null,var body: String = "")
    private val drafts = mutableMapOf<String,Draft>()
    private var tab = Tab.Tails
    private var scribes = false
    private var adjustUntil=0L
    private val path = mutableListOf(Location(Screen.List))
    private val here get() = path.last()
    private var state = PrismState(emptyList(),emptyList())
    private val me get() = state.rows.first()
    private fun find(id: String) = state.rows.firstOrNull { it.arc==id }
    // Both glass panels use the same inset and the same optical centers.
    private val gutter get()=dp(10)
    private val iconSlot get()=dp(54)
    private val cardEnd get()=dp(4)
    private val legacy by lazy { getSharedPreferences("glass",MODE_PRIVATE) }
    private val template by lazy { assets.open("Invoke").use{it.readBytes()} }
    private var themeInk = 0xff90ead7.toInt()
    private var prismHue=PrismHue()
    private val ripple by lazy { android.graphics.BitmapFactory.decodeResource(resources,R.drawable.inlay) }
    private var previewHeader:(Int)->Unit={}
    private var flux=Flux.Normal
    private var queuedFlux=Flux.Normal
    private var fluxSerial=0
    private lateinit var root: FrameLayout
    private lateinit var glass: PrismGlass
    private lateinit var header: LinearLayout
    private lateinit var workspace: LinearLayout
    private lateinit var stage: LinearLayout
    private lateinit var scroll: ScrollView
    private lateinit var content: LinearLayout
    private lateinit var dock: LinearLayout
    private lateinit var back: OnBackPressedCallback
    private var scanner: ScanPage? = null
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
        root.addView(glass,-1,-1)
        val frame=column()
        root.addView(frame,-1,-1)
        header=column().apply {visibility=View.GONE}
        workspace=column().apply {
            background=sheet(false,false)
            clipToOutline=true
            setPadding(dp(1),dp(1),dp(1),dp(1))
            addOnLayoutChangeListener { _,_,top,_,_,_,_,_,_->glass.belowHeader(top) }
        }
        stage=column()
        dock=column().apply {
            addOnLayoutChangeListener { _,_,top,_,bottom,_,_,_,_->glass.aboveControls(bottom-top) }
        }
        content=column().apply {setPadding(gutter,dp(1),gutter,dp(12))}
        scroll=ScrollView(this).apply {
            addView(content,-1,-2)
            isVerticalScrollBarEnabled=false
            isVerticalFadingEdgeEnabled=true
            setFadingEdgeLength(dp(8))
            addOnLayoutChangeListener { _,_,_,_,_,_,_,_,_->fitProjection() }
            setOnScrollChangeListener { _,_,_,_,_->if(glass.code!=null)glass.invalidate() }
        }
        frame.addView(header,-1,-2)
        frame.addView(workspace,LinearLayout.LayoutParams(-1,0,1f))
        workspace.addView(stage,-1,-2)
        workspace.addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
        workspace.addView(dock,-1,-2)
        ViewCompat.setOnApplyWindowInsetsListener(root) { _, inset ->
            val bars=inset.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            val ime=inset.getInsets(WindowInsetsCompat.Type.ime()).bottom
            root.setPadding(bars.left,bars.top,bars.right,bars.bottom)
            val air=dp(10)
            frame.setPadding(air,air,air,air+(ime-bars.bottom).coerceAtLeast(0))
            inset
        }
        setContentView(root)
        back=object:OnBackPressedCallback(false) {
            override fun handleOnBackPressed() { if(!busy)pop() }
        }
        onBackPressedDispatcher.addCallback(this,back)
        label("Opening Prism…")
        open("")
        if(saved==null)root.partDoors()
    }

    // Reusable high-contrast glass controls. All actions have a 48dp hit target.
    private fun column()=LinearLayout(this).apply { orientation=LinearLayout.VERTICAL }
    private fun strip()=LinearLayout(this).apply { gravity=Gravity.CENTER_VERTICAL }
    private fun pane(fill:Int=blue,edge:Int=0x294d83b4)=GradientDrawable().apply {
        setColor(fill); cornerRadius=dp(PRISM_RADIUS_DP).toFloat()
        if(edge!=0)setStroke(dp(1),edge)
    }
    private fun sheet(top:Boolean,eye:Boolean=false)=
        ChasedGlass(top,eye,themeInk,resources.displayMetrics.density,ripple)
    private fun text(value:String,size:Int=15,color:Int=ink,bold:Boolean=false)=TextView(this).apply {
        text=value;textSize=size.toFloat();setTextColor(color)
        if(bold)setTypeface(Typeface.DEFAULT,Typeface.BOLD)
    }
    private fun LinearLayout.put(v:View,w:Int=-1,h:Int=-2,weight:Float=0f,gap:Int=0) {
        addView(v,LinearLayout.LayoutParams(w,h,weight).apply { topMargin=dp(gap) })
    }
    private fun LinearLayout.flex(v:View,h:Int=-2)=put(v,0,h,1f)
    private fun add(v:View,gap:Int=10) = content.put(v,gap=gap)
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
    private fun edit(hintText:String,numeric:Boolean=false,initial:String="")=EditText(this).apply{
        hint=hintText;setTextColor(ink);setHintTextColor(dim);textSize=16f
        setSingleLine(true);isSaveEnabled=false
        inputType=if(numeric)InputType.TYPE_CLASS_NUMBER else InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        imeOptions=android.view.inputmethod.EditorInfo.IME_ACTION_DONE
        background=pane(0xe713253e.toInt());minHeight=dp(50)
        setPadding(dp(13),dp(10),dp(12),dp(10))
        setText(initial);setSelection(text.length)
    }
    private fun saltEditor(hint:String,initial:Long?=null)=edit(hint,initial=initial?.let{group(it)}?:"").apply{
        // Request a numeric keyboard but keep formatting punctuation in the Editable.
        setRawInputType(InputType.TYPE_CLASS_NUMBER)
        var formatting=false
        filters=arrayOf(InputFilter{src,start,end,dest,left,right->
            if(formatting || (end-start<=32 && SaltInput.accepts(src.subSequence(start,end)) &&
                dest.length-(right-left)+(end-start)<=32))null
            else {
                say("Enter whole units, up to 4,294,967,295.")
                dest.subSequence(left,right)
            }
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
    // One meter for all bounded UTF-8 inputs. No numeric or secret values
    // are interpreted as free text. A rejected edit preserves any selection.
    private fun budget(input:EditText,limit:Int,facets:Boolean=false):TextView {
        val meter=text("",12,dim).apply {
            gravity=Gravity.START
            setPadding(input.paddingLeft,0,0,0)
        }
        fun show(){
            val n=TextBudget.left(input.text,limit)
            meter.text=if(n==1)"1 byte left" else "$n bytes left"
            meter.setTextColor(when{
                n==0 -> warning
                n<=maxOf(2,limit/10) -> 0xffffc879.toInt()
                else -> dim
            })
        }
        input.filters=input.filters+InputFilter { src,start,end,dest,from,to ->
            if(TextBudget.fits(dest,from,to,src,start,end,limit))null
            // Only an entire, validated public reference has a compact binary Tail.
            else if(facets && from==0 && to==dest.length && end-start<=TextBudget.WORM &&
                feedReference(src.subSequence(start,end).toString())!=null)null
            else {
                if(end-start>1)say("Not enough space. Limit: $limit bytes.")
                dest.subSequence(from,to)
            }
        }
        input.doAfterTextChanged{show()}
        show()
        return meter
    }
    private fun bounded(hint:String,limit:Int=TextBudget.NAME,initial:String=""):EditText {
        val input=edit(hint,initial=initial)
        add(input)
        add(budget(input,limit),2)
        return input
    }
    private fun EditText.bytes()=text.toString().trim().encodeToByteArray()
    private fun say(message:String)=Toast.makeText(this,message,Toast.LENGTH_LONG).show()
    private fun title(value:String) { label(value,22,ink,true) }
    private val routed get()=link=="live" || link=="remembered"
    // All writes and network operations share one worker, never the UI thread.
    private fun <T> work(job:()->T, done:(T)->Unit) {
        if(busy)return
        busy=true
        worker.execute {
            val r=runCatching(job)
            main.post {
                if(isDestroyed || isFinishing)return@post
                busy=false
                r.onSuccess(done).onFailure {
                    val message=it.message?:"Could not open Relic."
                    if(state.rows.isEmpty() && content.childCount==1){
                        label(message);add(button("Retry"){recreate()})
                    }else say(message)
                }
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
        themeInk=profile.second
        fluxSerial++
        flux=profile.third
        queuedFlux=flux
        glass.flux(flux)
        glass.color(themeInk)
        home()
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
        }) {
            if(it==null)welcome() else enter(it)
        }
    }
    private fun saveTint(c:Int){
        if(busy || c==themeInk){glass.color(themeInk);return}
        val offset=scroll.scrollY
        work({runCatching { Relic.saveAccent(rgb(c)) }}){result->
            if(result.isSuccess)themeInk=c else say("Could not save this color.")
            glass.color(themeInk)
            render()
            scroll.doOnNextLayout { scroll.scrollTo(0,offset) }
        }
    }
    private fun welcome(){
        content.removeAllViews()
        title("Your phone is a Relic")
        label("Choose a public name for your QR. No colons.")
        val name=bounded("Your name")
        add(button("Create test profile",true) {
            val n=name.text.toString().trim()
            if(n.isEmpty())say("Choose a name.") else open(n)
        })
        add(button("Recover"){authenticate(Vault.Recover)})
        label("Test profile only · No app password",15,themeInk,true)
        label("Anyone with phone access can use this test profile. Uninstalling erases local data. Crumbs restore identity, not history. Use test data only.")
    }
    private fun change(job:()->ByteArray, done:(String)->Unit){
        work({ job().decodeToString() to Relic.snapshot() }) { (id,updated)->
            state=updated;done(id)
        }
    }

    private fun home(t:Tab=Tab.Tails){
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
        if(path.size==1 && scribes){scribes=false;render();return}
        if(path.size==1){ home();return }
        path.removeAt(path.lastIndex);render(restoring=true)
    }
    private fun choose(t:Tab){
        if(tab!=t)home(t)
        else if(here.view==Screen.List)push(Screen.Clear)
        else home(t)
    }
    private fun select(row:FacetRow){
        tab=when(row.kind){"Field"->Tab.Quarks;"Worm"->Tab.Worms;else->Tab.Mowsies}
        if(row.kind!="Scribe")scribes=false
        path.clear();path.add(Location(Screen.List));push(Screen.Object,row.arc)
    }
    private fun makeHeader(){
        header.removeAllViews()
        header.visibility=View.VISIBLE
        header.background=sheet(true)
        // Both panes have the same edge and the same amount of air.
        (workspace.layoutParams as LinearLayout.LayoutParams).topMargin=dp(10)
        // Reserve the open upper edge for the engraved eye, not for a new
        // control. Keep all content clear of the pinstripes and corner cuts.
        val eye=vault==null && here.view!=Screen.Scan && resources.configuration.screenHeightDp>=520
        workspace.background=sheet(false,eye)
        workspace.setPadding(dp(1),dp(if(eye)30 else 1),dp(1),dp(7))
        val line=strip().apply {
            setPadding(workspace.paddingLeft+gutter,0,workspace.paddingRight+gutter,0)
        }
        val own=(here.view==Screen.QR || here.view==Screen.Flux) && here.id==me.arc
        val mark=FacetButton(this,themeInk,true).apply{
            hit(if(vault!=null)"Show my Prism" else if(own)"Close Prism" else "My Prism"){
                when{
                    vault!=null -> render()
                    own -> pop()
                    else -> {
                        while(path.size>1 && here.view in listOf(Screen.Scan,Screen.Review))path.removeAt(path.lastIndex)
                        push(Screen.QR,me.arc)
                    }
                }
            }
        }
        line.put(mark,iconSlot,dp(54))
        val name=text(me.name,19,themeInk,true).apply {
            gravity=Gravity.CENTER;maxLines=1;ellipsize=TextUtils.TruncateAt.END
        }
        val identity=column().apply {
            gravity=Gravity.CENTER
            put(name)
            put(keyLabel(me.arc,12).apply{gravity=Gravity.CENTER})
        }
        line.flex(identity,dp(54))
        val receive=here.view==Screen.Scan || here.view==Screen.Review
        val receiveMark=plus().apply {
            isSelected=receive
            hit(if(receive)"Close scanner" else "Add"){
                if(receive){
                    if(here.view==Screen.Review)path.removeAt(path.lastIndex)
                    pop()
                }else push(Screen.Scan)
            }
        }
        line.put(receiveMark,iconSlot,dp(54))
        previewHeader={color->
            name.setTextColor(color)
            mark.ink=color
            receiveMark.ink=color
        }
        header.put(line)
        val tabs=strip()
        for(t in Tab.entries){
            val active=t==tab && !receive && !own && here.view!=Screen.Clear && here.view!=Screen.Rename
            val v=text(t.name,15,if(active)themeInk else dim,true).apply {
                gravity=Gravity.CENTER;isSelected=active
                if(active)background=pane(themeInk.opacity(25),themeInk.opacity(65))
                hit{choose(t)}
            }
            tabs.flex(v,dp(48))
        }
        tabs.setPadding(dp(4),0,dp(4),dp(4))
        header.put(tabs)
    }
    private fun render(restoring:Boolean=false){
        val loc=here
        if(loc.view!=Screen.Flux && flux!=queuedFlux)saveFlux()
        val shellPage=loc.view==Screen.List && tab==Tab.Mowsies && scribes
        if(!shellPage)adjustUntil=0L
        revision++
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
        scanner?.Exit();scanner=null
        closeVault()
        startProjection()
        glass.project(null)
        glass.shield(false)
        content.removeAllViews();stage.removeAllViews();dock.removeAllViews()
        stage.setPadding(0,0,0,0)
        dock.setPadding(0,0,0,0);dock.background=null
        scroll.scrollTo(0,0)
        back.isEnabled=path.size>1 || tab!=Tab.Tails
        val clear=loc.view==Screen.Clear
        val preview=loc.view==Screen.Flux
        val projected=loc.view==Screen.QR || loc.view==Screen.Shared || loc.view==Screen.Review
        val projection=projected || loc.view==Screen.Purge
        scroll.isFillViewport=projected || preview
        content.gravity=Gravity.TOP
        content.setPadding(gutter,dp(1),gutter,dp(if(projected)6 else 12))
        glass.frost(clear || preview,preview,preview || projected)
        // Clear leaves the empty etched pane in front of the turning Prism.
        makeHeader()
        scroll.animate().cancel()
        scroll.alpha=when {
            shellPage && adjustUntil>SystemClock.uptimeMillis() -> 1f
            projection -> .05f
            else -> .32f
        }
        if(scroll.alpha<1f)scroll.animate().alpha(1f).setDuration(if(projection)220L else 160L).start()
        val item=find(loc.id)
        when(loc.view){
            Screen.Clear -> Unit
            Screen.Flux -> fluxControls(true)
            Screen.List -> listing()
            Screen.Scan -> receive()
            Screen.Review,Screen.Shared -> projection(loc.ref!!,true)
            Screen.Rename -> rename()
            Screen.Genesis,Screen.Spawn -> creation(loc.view==Screen.Genesis)
            else -> if(item==null)label("This item is no longer available.") else when(loc.view){
                Screen.QR -> facet(item)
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
    private fun ambiguous(arc:String)=state.rows.any{it.arc!=arc && it.shortArc==shortKey(arc)}
    // Addresses in lists, pickers and review cards are part of the row's hit area.
    private fun keyLabel(arc:String,size:Int=14)=text(shortKey(arc),size,dim).apply{
        typeface=Typeface.MONOSPACE
        maxLines=1;ellipsize=TextUtils.TruncateAt.MIDDLE
        textDirection=View.TEXT_DIRECTION_LTR
    }
    private fun address(arc:String,underQr:Boolean=false){
        val key=keyLabel(arc).apply{
            gravity=Gravity.CENTER;minHeight=dp(48)
            if(!underQr)return@apply
            val restore=Runnable{text=shortKey(arc);setTextColor(dim)}
            hit("Copy Arc "+shortKey(arc)){
                try{
                    getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("Arc",arc))
                    removeCallbacks(restore)
                    text="Arc copied";setTextColor(themeInk)
                    postDelayed(restore,1150)
                }catch(_:RuntimeException){say("Clipboard unavailable.")}
            }
        }
        add(key,2)
        if(ambiguous(arc))label("Another Facet has the same abbreviation. Copy and compare the full Arcs.",14,warning)
    }
    private fun projection(ref:ScanIdentity,received:Boolean,row:FacetRow?=null){
        val own=row?.arc==me.arc
        // A Scribe still shares a Mowsie wire reference. Only the local
        // heading uses its role; names, Arcs and QR bytes are untouched.
        val kind=if(own)"PRISM" else (row?.kind ?: ref.Kind).uppercase(java.util.Locale.ROOT)
        val heading=text(kind,16,themeInk,true).apply {
            gravity=Gravity.CENTER;letterSpacing=.16f;minHeight=dp(38)
        }
        add(heading,0)
        val caption=text(ref.Name,23,ink,true).apply {
            gravity=Gravity.CENTER;minHeight=dp(48)
            if(own)hit("Edit Prism name"){push(Screen.Rename)}
        }
        val nameColor=if(row?.blocked==true)dim else ink
        caption.setTextColor(nameColor)
        val restore=Runnable {caption.text=ref.Name;caption.setTextColor(nameColor)}
        val tile=PublicCode(this,ref.Text,themeInk).apply {
            hit("Copy "+ref.Kind+" QR"){
                runCatching { copyImage() }.onSuccess{
                    caption.removeCallbacks(restore)
                    caption.text="Facet copied";caption.setTextColor(themeInk)
                    caption.postDelayed(restore,1350)
                }.onFailure { say("Could not copy this QR.") }
            }
            colorGesture(prismHue,{themeInk}){c,final->
                color=c
                heading.setTextColor(c)
                previewHeader(c)
                glass.color(c)
                if(final)saveTint(c)
            }
            addOnLayoutChangeListener { _,_,_,_,_,_,_,_,_->glass.invalidate() }
        }
        val side=dp(278)
        content.addView(tile,LinearLayout.LayoutParams(side,side).apply{
            gravity=Gravity.CENTER_HORIZONTAL;topMargin=dp(18)
        })
        glass.project(tile)
        scroll.doOnNextLayout{fitProjection()}
        add(caption,9)
        address(ref.PublicKey,underQr=true)
        if(received){
            val known=find(ref.PublicKey)
            val mismatch=known!=null && !ref.matches(known)
            when{
                mismatch -> label("That address belongs to a different kind of object.",15,warning)
                known?.blocked==true -> label("This address is blocked.",15,warning)
                known!=null -> {
                    label("Already in Prism as "+known.name,14)
                    add(button("Open",true){if(known.arc==me.arc)home() else select(known)})
                }
                else -> {
                    val page=here
                    val etch=addAction("Etch into Prism",primary=true){
                        if(here!==page)return@addAction
                        change({Relic.follow(ref.Text.encodeToByteArray())}){arc->
                            find(arc)?.let(::select) ?: home(Tab.Mowsies)
                        }
                    }
                    // A second tap of Paste must not also approve a new Facet.
                    etch.isEnabled=false
                    etch.postDelayed({etch.isEnabled=true},android.view.ViewConfiguration.getDoubleTapTimeout().toLong())
                    scanAction(etch)
                }
            }
        }else if(own){
            fluxControls(false)
        }else if(row!=null)relationship(row)
    }
    private fun fitProjection(){
        val tile=glass.code ?: return
        if(scroll.width<=0 || scroll.height<=0)return
        // Work from the measured viewport after insets and the action dock.
        // Keep a scannable minimum on short screens and allow scrolling.
        val room=scroll.width-content.paddingLeft-content.paddingRight
        val side=minOf(dp(278),room,(scroll.height-dp(170)).coerceAtLeast(dp(176)))
        if(side>0 && side!=tile.layoutParams.width){
            tile.layoutParams=tile.layoutParams.apply{width=side;height=side}
        }
        // Align the tile to the same Horizon used for Tails and Flux.
        // If content must scroll, keep the title visible above the tile.
        if(tile.top>0 && side>0){
            val before=tile.top-content.paddingTop
            val pad=maxOf(dp(1),(glass.artHeight-side)/2-scroll.top-before)
            if(pad!=content.paddingTop)content.setPadding(gutter,pad,gutter,content.paddingBottom)
        }
        glass.invalidate()
    }
    private fun prepareDock(){
        dock.setPadding(dp(12),dp(6),dp(12),dp(11))
    }
    // Own Prism only. Keeping all three row heights fixed makes the same
    // Flux target open AND close the live preview, even on a short screen.
    private fun fluxControls(preview:Boolean){
        prepareDock()
        val row=dp(49)
        dock.put(button("Flux"){if(preview)pop() else push(Screen.Flux,me.arc)},h=row)
        if(!preview){
            dock.put(button("Crumbs"){authenticate(Vault.Crumbs)},h=row,gap=9)
            dock.put(button("Recover"){authenticate(Vault.Recover)},h=row,gap=9)
            return
        }
        val label=text(flux.name,16,ink,true).apply {
            gravity=Gravity.CENTER
            background=pane()
            accessibilityLiveRegion=View.ACCESSIBILITY_LIVE_REGION_POLITE
        }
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
                    label.text=flux.name
                    v.contentDescription="Flux: "+flux.name
                    glass.flux(flux)
                    if(!dragging)saveFlux() // keyboard and accessibility adjustments
                }
            })
        }
        dock.put(label,h=row,gap=9)
        dock.put(FrameLayout(this).apply {background=pane();addView(slider,-1,-1)},h=row,gap=9)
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
                    if(here.view==Screen.Flux)render()
                }
                say("Could not save Flux.")
            }
        }
    }

    private fun relationship(row:FacetRow){
        fun action(mode:String):TextView {
            val active=row.merit==mode
            val caption=if(active)if(mode=="Pin")"Unpin" else "Unblock" else mode
            return button(caption){
                val next=if(active)"Align" else mode
                val y=scroll.scrollY
                change({Relic.merit(row.id,next.encodeToByteArray())}){
                    render()
                    scroll.doOnNextLayout{scroll.scrollTo(0,y)}
                }
            }.apply{
                val tint=if(mode=="Block")warning else themeInk
                setTextColor(tint)
                if(active)background=pane(tint.opacity(34),tint.opacity(120))
            }
        }
        prepareDock()
        dock.put(action("Pin"))
        dock.put(action("Block"),gap=9)
        if(row.kind=="Field" && !row.blocked && row.held!=null){
            dock.put(button(if(row.purging)"Purge requested" else "Purge"){push(Screen.Purge,row.arc)},gap=9)
        }
        if(row.kind=="Scribe" && !row.blocked){
            val excluded=row.info=="Excluded"
            dock.put(button(if(excluded)"Allow" else "Shun"){
                change({Relic.excludeFromShell(row.id,!excluded)}){render()}
            },gap=9)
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
                    (state.rows.isEmpty() || (here.view==Screen.QR && here.id==me.arc))){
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
            say("Set a secure screen lock on this phone before using "+request.name+".")
            return
        }
        pauseProjection()
        vaultRequest=request
        try { credential.launch(intent) }
        catch(_:RuntimeException){vaultRequest=null;startProjection();say("Phone verification unavailable.")}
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
        back.isEnabled=true
        val token=++revision
        if(state.rows.isNotEmpty())makeHeader()
        privatePage(request.name)
        if(request==Vault.Recover){recoverForm();return}
        worker.execute {
            val result=runCatching{Relic.crumbs()}
            main.post {
                try {
                    if(!resumed || isDestroyed || revision!=token || vault!=Vault.Crumbs)return@post
                    result.onSuccess{showCrumbs(it)}.onFailure{exitVault();say("Cannot open Crumbs.")}
                }finally{result.getOrNull()?.fill(0)}
            }
        }
    }
    private fun showCrumbs(bytes:ByteArray){
        label("Keep these 12 words private. Anyone with them can use your identity.",15,warning)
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
            label("A keyboard, clipboard history or scrcpy may copy the words to other devices. Disconnect mirroring first.",15,warning)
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
        catch(_:RuntimeException){say("Clipboard unavailable.");return}
        say("Crumbs copied. Clear any clipboard history after use.")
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
        label("Type or paste your 12 Crumbs. Only use a test identity on this phone.",15)
        val input=edit("12 Crumbs").apply{
            inputType=InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            imeOptions=EditorInfo.IME_ACTION_DONE or EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
            filters=arrayOf(InputFilter.LengthFilter(256))
        }
        add(input);sensitiveView=input
        add(button("Paste"){
            val clip=getSystemService(ClipboardManager::class.java).primaryClip
            val pasted=clip?.takeIf{it.itemCount>0}?.getItemAt(0)?.text
            if(pasted.isNullOrBlank() || pasted.length>256)say("Copy 12 words first.")
            else {input.setText(pasted.toString().replace('\n',' ').replace('\r',' '));input.setSelection(input.length())}
        })
        add(button("Check address",true){
            val b=input.text.toString().replace('\r',' ').trim().lowercase().encodeToByteArray()
            if(b.isEmpty()){say("Enter 12 Crumbs.");return@button}
            input.text.clear()
            val token=revision
            work({
                try {Relic.inspect(b).decodeToString()}catch(t:Throwable){b.fill(0);throw t}
            }){arc->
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
        label("This test profile has no app password.",14)
        add(button("Select Prism",true){
            val b=recovery?:return@button
            recovery=null
            val dir=folder
            work({
                try {
                    Relic.recover(dir,b,arc.encodeToByteArray(),template)
                    opened()
                }finally { b.fill(0) }
            }){
                drafts.clear()
                enter(it)
            }
        })
        add(button("Start over"){privatePage("Recover");recoverForm()})
    }

    private fun scanAction(action:View){
        dock.setPadding(gutter,dp(6),gutter,dp(10))
        dock.put(action,h=dp(51))
    }

    private fun receive(){
        val lens=ScanPage(this){resumed && here.view==Screen.Scan && !isFinishing}
        scanner=lens
        val input=edit("Public text")
        fun recognize(ref:ScanIdentity){
            if(scanner!==lens || !resumed || busy || here.view!=Screen.Scan)return
            val known=find(ref.PublicKey)
            // Keep the local name and Merit. Neither a scan nor a paste grants access.
            if(known!=null && !known.blocked && ref.matches(known))push(Screen.QR,known.arc)
            else push(Screen.Review,ref=ref)
        }
        lens.OnRecognized=::recognize
        lens.OnPasteTap={
            if(scanner===lens && resumed && !busy){
                lens.PasteQrImage()
                if(scanner===lens)root.performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK)
            }
        }
        content.put(lens,h=dp(320),gap=12)
        scanAction(button("Paste",true){lens.PasteQrImage()})
        add(input)
        add(budget(input,TextBudget.REFERENCE),2)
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
        val name=bounded("Name",initial=me.name)
        label("Your Arc stays the same. No colons.",14)
        add(button("Save name",true){
            val b=name.bytes();change({Relic.rename(b)}){pop()}
        })
        add(button("Cancel"){pop()})
    }

    // The amount keeps its own line and never competes with the currency name.
    private fun balance(units:Long)=text(group(units),17,themeInk,true).apply{
        textDirection=View.TEXT_DIRECTION_LTR
    }
    private fun group(value:Long)=SaltInput.group(value)
    private val order=compareBy<FacetRow>{when(it.merit){"Pin"->0;"Block"->2;else->1}}
        .thenBy{it.name.lowercase()}
    private fun plus(color:Int=themeInk)=FacetButton(this,color,true,actionMark=true).apply {
        minimumHeight=dp(49)
    }

    // The label and glyph are one tap target. Full-width actions reserve
    // matching space on both sides so the word itself is centered.
    private fun addAction(caption:String,compact:Boolean=false,primary:Boolean=false,action:()->Unit)=strip().apply {
        val color=if(primary)dark else themeInk
        background=if(primary)pane(themeInk,0) else pane()
        minimumHeight=dp(49)
        val label=text(caption,16,color,true).apply{gravity=Gravity.CENTER}
        if(compact){
            label.setPadding(dp(12),0,0,0)
            put(label,-2)
        }else{
            put(View(context),iconSlot,1)
            flex(label)
        }
        // A custom View with wrap_content consumes the entire bounded height
        // of the Worm header. Size just the icon; the text can still grow.
        put(plus(color).apply{importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO},
            if(compact)iconSlot-2*cardEnd else iconSlot,dp(49))
        hit(caption,action)
    }
    private fun symbol(row:FacetRow)=FacetButton(this,if(row.blocked)dim else themeInk,row.merit=="Pin").apply {
        val status=when(row.merit){"Pin"->"pinned";"Block"->"blocked";else->"neutral"}
        hit(row.name+" Facet, "+status){push(Screen.QR,row.arc)}
    }
    private fun facetBar(row:FacetRow,detail:Boolean):LinearLayout=strip().apply{
        background=if(detail)pane(0xf21a3049.toInt(),themeInk.opacity(70))
            else pane(0xcc142842.toInt(),themeInk.opacity(43))
        setPadding(0,dp(5),cardEnd,dp(5))
        if(row.blocked)alpha=.6f
        put(symbol(row),iconSlot,dp(57))
    }
    private fun facetBody()=column().apply {
        setPadding(dp(3),dp(4),dp(6),dp(4))
        gravity=Gravity.CENTER_VERTICAL
        minimumHeight=dp(57)
    }
    private fun card(row:FacetRow,detail:Boolean=false,showAddress:Boolean=true,pick:(()->Unit)?=null){
        val bar=facetBar(row,detail)
        val body=facetBody().apply{
            val field=row.kind=="Field"
            val caption=if(detail && field && row.held!=null)row.currency else row.name
            put(text(caption,18,nameInk(row),true))
            when{
                row.blocked -> Unit
                field && row.held!=null -> put(balance(row.held))
                field -> put(text("Awaiting state",14,dim))
                row.person -> if(showAddress)put(keyLabel(row.arc))
                !detail -> state.wormPreview(row.arc)?.let{preview->
                    put(text(preview,14,dim).apply{maxLines=1;ellipsize=TextUtils.TruncateAt.END})
                }
            }
            hit("Open "+row.name){
                when {
                    row.blocked -> push(Screen.QR,row.arc)
                    pick!=null -> pick()
                    here.view==Screen.Object && here.id==row.arc -> push(Screen.QR,row.arc)
                    else -> select(row)
                }
            }
        }
        bar.flex(body)
        if(!row.blocked && row.kind=="Worm" && !row.needsScale){
            bar.put(plus().apply{
                hit("Scale "+row.name){push(Screen.Scale,row.arc)}
            },iconSlot-2*cardEnd,dp(50))
        }
        if(!detail){add(bar);return}
        if(row.kind=="Field" && !row.purging){
            bar.put(plus().apply{
                refresh=true
                hit("Sync "+row.name){work({Relic.sync(row.id)}){say("Sync requested")}}
            },iconSlot-2*cardEnd,dp(50))
        }
        stage.setPadding(gutter,dp(10),gutter,0)
        stage.put(bar)
    }
    private fun senderLine(name:String,own:Boolean)=text(name,14,
        if(own)themeInk.opacity(207) else themeInk,true).apply{
        maxLines=1;ellipsize=TextUtils.TruncateAt.END
    }
    private fun event(value:String,sender:String?=null,own:Boolean=false){
        add(column().apply {
            background=pane(if(own)0xc813263e.toInt() else 0xbb172c47.toInt(),themeInk.opacity(41))
            setPadding(dp(16),dp(10),dp(16),dp(12))
            if(sender!=null)put(senderLine(sender,own))
            put(text(value,17,if(own)ink.opacity(216) else ink),gap=if(sender==null)0 else 3)
        })
    }
    private fun tailCard(t:TailRow,source:FacetRow,showType:Boolean){
        val bar=facetBar(source,false)
        val body=facetBody()
        val name=strip()
        name.flex(text(source.name,18,ink,true).apply{
            maxLines=1;ellipsize=TextUtils.TruncateAt.END
        })
        if(showType)name.put(text(t.type(source),13,themeInk,true).apply{
            setPaddingRelative(dp(6),0,0,0)
        },-2)
        body.put(name)
        body.put(text(t.preview(source),16,dim).apply{
            maxLines=1;ellipsize=TextUtils.TruncateAt.END
            if(t.units!=null)textDirection=View.TEXT_DIRECTION_LTR
        },gap=2)
        body.hit("Open "+source.name){select(source)}
        bar.flex(body)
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
            tailCard(t,row,showType=sender==null)
            displayed++
        }
        if(displayed==0)label(if(sender==null)"No Tails yet. Open Worms or Quarks to start." else
            "No associated Tails on this phone.")
    }
    private fun nameInk(row:FacetRow):Int=when{
        row.blocked -> dim
        row.kind!="Scribe" -> ink
        row.merit!="Pin" -> dim
        // Same 256-hue wheel as desktop Canvas::PutScribe.
        else -> Color.HSVToColor(floatArrayOf(row.arc.take(2).toInt(16)*360f/256f,.69f,.88f))
    }

    private fun moveScribe(arc:String,inside:Boolean){
        val row=find(arc)?:return
        if(row.kind!="Scribe" || row.blocked || busy)return
        val reserve=state.shell.action(arc,inside)?:return
        change({Relic.reserve(row.id,reserve)}){redrawShell()}
    }

    private fun scribeCard(row:FacetRow):View{
        val reserved=state.shell.reserved(row.arc)
        val member=row.arc in state.shell.seats
        val card=facetBar(row,false)
        if(member){
            // Inset only the visible Facet. Keep the full touch targets
            // centered on the same columns as Prism and the header +.
            val edge=dp(8)
            card.background=InsetDrawable(card.background,edge,0,edge,0)
            card.setPadding(0,dp(5),cardEnd,dp(5))
        }
        val body=facetBody().apply {
            put(text(row.name,if(member)16 else 17,if(row.info=="Excluded")dim else nameInk(row),true).apply {maxLines=1;ellipsize=TextUtils.TruncateAt.END})
            val status=state.shell.status(row,link.isNotEmpty())
            put(text(status,13,dim))
            hit("Open "+row.name+", "+status){push(Screen.QR,row.arc)}
        }
        card.flex(body)
        if(!row.blocked && row.info!="Excluded"){
            val action=if(reserved)"Release "+row.name+" and keep pinned" else "Choose "+row.name+" for Shell"
            card.put(plus().apply{
                minus=reserved
                hit(action){moveScribe(row.arc,!reserved)}
            },iconSlot-2*cardEnd,dp(49))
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
        val title=text("Shell",18,themeInk,true).apply{gravity=Gravity.CENTER}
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
            background=pane(0x99102238.toInt(),themeInk.opacity(125))
            setPadding(0,0,0,dp(8))
        }
        inside.put(shellTitle(shell))
        if(shell.count==0)inside.put(text("Add Scribes",15,dim).apply{gravity=Gravity.CENTER},-1,dp(44))
        list.filter{it.arc in shell.seats}.sortedByDescending{shell.reserved(it.arc)}
            .forEach{inside.put(scribeCard(it),gap=4)}
        add(inside)
        // Upgrade offers use the same compact name + action as other rows.
        for(s in state.stock)add(addAction(s.name){
            change({Relic.pinDefault(s.arc.encodeToByteArray())}){redrawShell()}
        },gap=6)
        list.filter{it.arc !in shell.seats}.sortedBy{
            when {it.blocked -> 2; it.info=="Excluded" -> 1; else -> 0}
        }.forEach{add(scribeCard(it),gap=8)}
    }

    private fun listing(){
        when(tab){
            Tab.Tails -> activityFor()
            Tab.Mowsies -> {
                val list=state.rows.filter{it.person && (!scribes || it.kind=="Scribe")}.sortedWith(order)
                add(button("Scribes",scribes){scribes=!scribes;render()}.apply {isSelected=scribes})
                if(scribes)scribeShell(list) else {
                    if(list.isEmpty())label("Tap + to add a public Mowsie reference.")
                    list.forEach{card(it)}
                }
            }
            Tab.Quarks -> {
                add(addAction("Genesis"){push(Screen.Genesis)})
                state.rows.filter{it.kind=="Field"}.sortedWith(order).forEach{card(it)}
            }
            Tab.Worms -> {
                add(addAction("Spawn"){push(Screen.Spawn)})
                state.rows.filter{it.kind=="Worm"}.sortedWith(order).forEach{card(it)}
            }
        }
    }
    private fun creation(field:Boolean){
        title(if(field)"Genesis" else "Spawn")
        val name=bounded(if(field)"Field name" else "Worm name")
        val unit=if(field)bounded("Currency name · Salt by default") else null
        val supply=if(field)saltEditor("Total supply").also{add(it)} else null
        label(if(field)"Genesis projects to your Shell if a route is available."
            else "Encrypted Worm heads can be shared with peers.",14)
        add(button(if(field)"Create Field" else "Spawn Worm",true){
            val n=name.bytes()
            val c=unit?.text?.toString()?.trim()?.ifBlank{"Salt"}?.encodeToByteArray()
            val total=supply?.let{SaltInput.parse(it.text)}?:0L
            if(field && total==0L){say("Enter a supply from 1 to 4,294,967,295.");return@button}
            change({ if(c==null)Relic.worm(n) else Relic.field(n,c,total) }){ id->
                select(find(id)!!)
                if(field)say(if(!routed)"Genesis saved locally" else "Genesis saved · Receipt unconfirmed")
            }
        })
        add(button("Cancel"){pop()})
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
                        if(ref==null || item.kind=="Quark")event(item.text,name,own)
                        if(ref!=null)add(sharedCard(ref,sender=if(item.kind=="Quark")null else name,own=own),if(item.kind=="Quark")3 else 10)
                    }
                    scroll.doOnNextLayout { if(serial==revision)scroll.scrollTo(0,returnY?:content.height) }
                }.onFailure{label("Unable to load Tails.")}
            }
        }
        if(row.purging)label("Requesting a replacement Singularity…") else composer(row,worm)
    }
    private fun draft(row:FacetRow)=drafts.getOrPut(row.arc){Draft()}
    /** Public Facets can be inspected here but never followed merely by arriving. */
    private fun sharedCard(ref:ScanIdentity,compact:Boolean=false,
                           sender:String?=null,own:Boolean=false):LinearLayout {
        val known=find(ref.PublicKey)
        val inactive=known?.blocked==true
        val color=if(inactive)dim else themeInk
        return strip().apply{
            background=pane(0xed172d46.toInt(),color.opacity(64))
            setPadding(0,dp(3),dp(6),dp(3))
            put(FacetButton(context,color,known?.merit=="Pin"),iconSlot,dp(48))
            val title=text(ref.Name,16,if(inactive)dim else if(own)ink.opacity(216) else ink,true).apply{
                gravity=Gravity.CENTER_VERTICAL
                if(compact)TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,12,16,1,
                    android.util.TypedValue.COMPLEX_UNIT_SP)
                maxLines=2
            }
            if(sender==null)flex(title,dp(48))
            else flex(facetBody().apply{
                put(senderLine(sender,own))
                put(title,gap=3)
            })
            hit((sender?.let{"$it · "}?:"")+"Review "+ref.Kind+" "+ref.Name){push(Screen.Shared,ref=ref)}
        }
    }
    private fun pasteFeed(input:EditText){
        // User gesture only. Our QR clip carries canonical text alongside its PNG.
        // Do not fetch URIs or import clips marked private by this app or the OS.
        val board=getSystemService(ClipboardManager::class.java)
        val clip=runCatching{board.primaryClip}.getOrNull()
        if(clip==null || clip.itemCount==0){say("Copy text or a public Facet first.");return}
        if(clip.description.extras?.getBoolean("android.content.extra.IS_SENSITIVE",false)==true ||
            clip.description.label?.toString()?.startsWith("Crumbs ")==true){
            say("Private clipboard content cannot be fed.");return
        }
        val pasted=clip.getItemAt(0).text
        if(pasted.isNullOrBlank()){say("Paste text or a public Facet. Use the top + for QR images.");return}
        if(pasted.length>TextBudget.WORM){say("Paste exceeds 512 bytes.");return}
        val from=minOf(input.selectionStart,input.selectionEnd).coerceAtLeast(0)
        val to=maxOf(input.selectionStart,input.selectionEnd).coerceAtLeast(from)
        val value=pasted.toString()
        if(input.length()!=to-from && ScanProtocol.Recognize(value)!=null){
            say("Clear the message before adding a Facet.");return
        }
        input.text.replace(from,to,value)
    }
    private fun feedReference(value:String):ScanIdentity? {
        val text=value.trim()
        if(!text.startsWith("Field:") && !text.startsWith("Mowsie:") && !text.startsWith("Worm:"))return null
        return ScanProtocol.Recognize(text)
    }
    private fun composerButton(caption:String,primary:Boolean=false,amount:Boolean=false,action:()->Unit)=
        button(caption,primary,action).apply{
            maxLines=if(amount)1 else 2
            if(amount)textDirection=View.TEXT_DIRECTION_LTR
            setPadding(dp(4),dp(3),dp(4),dp(3))
            TextViewCompat.setAutoSizeTextTypeUniformWithConfiguration(this,11,16,1,
                android.util.TypedValue.COMPLEX_UNIT_SP)
        }
    private fun composer(row:FacetRow,worm:Boolean){
        val d=draft(row)
        dock.setPadding(gutter,dp(6),gutter,dp(10))
        val payment=if(worm)null else {
            val recipient=find(d.recipient)?.takeIf{it.person && !it.blocked}
            if(recipient==null){
                dock.put(button("Recipient",true){push(Screen.Recipient,row.arc)});return
            }
            val units=d.amount
            val line=strip()
            line.flex(composerButton(recipient.name){push(Screen.Recipient,row.arc)},dp(50))
            line.put(View(this),dp(6),1)
            line.flex(composerButton(units?.let{group(it)}?:"Amount",units==null,true){
                push(Screen.Amount,row.arc)
            },dp(50))
            dock.put(line)
            if(units==null)return
            QuarkSelection(row,recipient,units)
        }
        val input=edit(if(worm)"Feed…" else "Message…").apply {
            setSingleLine(false)
            setHorizontallyScrolling(false)
            maxLines=5
            gravity=Gravity.CENTER_VERTICAL or Gravity.START
            background=null
            setPadding(dp(13),dp(10),dp(4),dp(10))
            if(payment!=null){
                // Keep visual wrapping but ask the IME for Send, even for a blank memo.
                setRawInputType(InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS)
                imeOptions=EditorInfo.IME_ACTION_SEND
            }else imeOptions=EditorInfo.IME_ACTION_NONE
            setText(d.body)
            setSelection(length())
        }
        val count=budget(input,if(worm)TextBudget.WORM else TextBudget.QUARK,facets=true)
        val slot=FrameLayout(this).apply {addView(input,-1,-2)}
        val action=plus()
        val drawn=revision
        var attachment:ScanIdentity?=null
        var sendAfter=0L
        fun submit(){
            if(!resumed || busy || drawn!=revision || drafts[row.arc]!==d ||
                !action.isAttachedToWindow || !action.hasWindowFocus() || SystemClock.uptimeMillis()<sendAfter)return
            val body=attachment?.Text?:d.body
            if(payment!=null){
                if(d.recipient!=payment.recipient.arc || d.amount!=payment.units)return
                val problem=payment.unavailable(state,routed)
                if(problem!=null)say(problem) else sendQuark(payment,body.encodeToByteArray())
            }else if(body.isNotBlank()){
                work({
                    Relic.note(row.id,body.encodeToByteArray())
                    runCatching {Relic.snapshot()}
                }){ updated->
                    updated.onSuccess{state=it}
                    if(d.body==body || attachment?.Text==body)d.body=""
                    render()
                    if(!routed)say("Saved locally")
                }
            }
        }
        // Keep Paste in its usual position. An invitation has no memo, so
        // it also needs a visible send action on keyboards without Send.
        val blankSend=payment?.let { selected ->
            plus().apply {
                send=true
                hit("Send Quark: "+group(selected.units)+" "+row.currency+" to "+selected.recipient.name){
                    if(d.body.isEmpty() && attachment==null)submit()
                }
            }
        }
        fun preview(value:String){
            blankSend?.visibility=if(value.isEmpty())View.VISIBLE else View.GONE
            val ref=feedReference(value)
            action.send=value.isNotEmpty()
            action.contentDescription=when{
                value.isEmpty() -> "Paste"
                worm -> "Send to "+row.name
                else -> "Send Quark: "+group(payment!!.units)+" "+row.currency+" to "+payment.recipient.name
            }
            if(ref==attachment)return
            attachment=ref
            if(slot.childCount>1)slot.removeViewAt(1)
            input.visibility=if(ref==null)View.VISIBLE else View.GONE
            count.visibility=input.visibility
            if(ref!=null){
                getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
                val card=sharedCard(ref,true)
                card.put(plus().apply {
                    minus=true
                    hit("Remove Facet"){input.text.clear()}
                },dp(48),dp(48))
                slot.addView(card,-1,-2)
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
        action.hit {
            if(d.body.isEmpty()){
                sendAfter=SystemClock.uptimeMillis()+android.view.ViewConfiguration.getDoubleTapTimeout()
                pasteFeed(input)
            }else submit()
        }
        preview(d.body)
        dock.put(strip().apply{
            background=pane(0xe713253e.toInt())
            gravity=Gravity.BOTTOM
            if(blankSend!=null)put(blankSend,iconSlot,dp(50))
            flex(slot)
            put(action,iconSlot,dp(50))
        },gap=if(worm)0 else 6)
        dock.put(count,gap=2)
    }
    private fun sendQuark(payment:QuarkSelection,memo:ByteArray){
        work({
            payment.send(memo)
            // A failed refresh after admission must not leave a payable draft.
            runCatching { Relic.snapshot() }
        }){ updated ->
            drafts.remove(payment.field.arc)
            updated.onSuccess{state=it}
            find(payment.field.arc)?.let{select(it)} ?: home(Tab.Quarks)
            say(if(updated.isSuccess)"Admitted locally · Receipt unconfirmed"
                else "Quark admitted. Check Tails before sending again.")
        }
    }
    private fun pick(row:FacetRow) {
        val scale=here.view==Screen.Scale
        title(if(scale)"Scale "+row.name else "Recipient")
        val page=here
        // The opening tap must never also authorize a Scale on the next screen.
        val ready=SystemClock.uptimeMillis()+android.view.ViewConfiguration.getDoubleTapTimeout()
        val list=state.rows.filter{it.person && !it.blocked}.sortedWith(order)
        if(list.isEmpty())label("Use + to add a Mowsie first.")
        // A shared name must still be distinguishable before choosing a recipient.
        val names=list.groupingBy{it.name.lowercase()}.eachCount()
        list.forEach{target->card(target,showAddress=names[target.name.lowercase()]!=1){
            if(here!==page)return@card
            if(!scale){
                draft(row).recipient=target.arc
                pop()
            }else if(SystemClock.uptimeMillis()>=ready){
                val current=find(target.arc)
                if(current==null || current.blocked || !current.person || current.name!=target.name ||
                    find(row.arc)?.let{it.needsScale || it.blocked}!=false){
                    say("Choose an available recipient.");render()
                }else if(!routed)say("No Scribe route yet.")
                else work({
                    Relic.scale(row.id,target.id)
                    runCatching {Relic.snapshot()}
                }){updated->
                    updated.onSuccess{state=it}
                    pop()
                    say("Scale sent to "+target.name)
                }
            }
        }}
        add(button("Cancel"){pop()})
    }
    private fun amount(row:FacetRow){
        title("Amount")
        label(row.currency,17,ink,true)
        add(balance(row.held?:0L),2)
        val d=draft(row)
        val n=saltEditor("Amount",d.amount);add(n)
        add(button("Use amount",true){
            val v=SaltInput.parse(n.text)?:0L
            if(v<=0 || v>(row.held?:0))say("Enter an amount within your balance.")
            else {d.amount=v;pop()}
        })
        add(button("Cancel"){pop()})
        n.post { if(n.isAttachedToWindow){n.requestFocus();getSystemService(InputMethodManager::class.java).showSoftInput(n,0)} }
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
                    if(!routed)say("No Scribe route yet.")
                    else change({Relic.purge(row.id,from)}){pop();say("Purge requested")}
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
                        if(!busy && version==revision && (projection!=state || next!=link)){
                            link=next;state=projection
                            if(here.view in listOf(Screen.List,Screen.Object,Screen.Purge)
                                && !content.hasFocus() && !dock.hasFocus()){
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
            main.post {if(!isDestroyed)say("Check local storage. Could not finish saving.")}
        }}
    }
    override fun onPause(){
        if(here.view==Screen.Flux)saveFlux()
        resumed=false
        if(vault!=null)exitVault()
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
        super.onResume();resumed=true;glass.active(true);scanner?.Enter(false)
        startProjection()
    }
    override fun onRequestPermissionsResult(code:Int,perms:Array<out String>,grants:IntArray){
        super.onRequestPermissionsResult(code,perms,grants)
        if(code==ScanPage.PermissionCode)scanner?.PermissionResult(grants.firstOrNull()==PackageManager.PERMISSION_GRANTED)
    }
}
