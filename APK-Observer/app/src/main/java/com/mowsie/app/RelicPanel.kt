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
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.TextWatcher
import android.text.InputFilter
import android.text.InputType
import android.text.TextUtils
import android.view.Gravity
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
    private enum class Screen { List, Clear, Object, QR, Rename, Scan, Review, Shared, Genesis, Spawn,
        Recipient, Amount, Scale, Invite }
    private class Location(val view:Screen,val id:String="",val ref:ScanIdentity?=null){
        var offset=0
        var form:List<Pair<String,Int>> = emptyList()
    }
    private data class Draft(var recipient: String = "",var amount: Long? = null,var body: String = "")
    private val drafts = mutableMapOf<String,Draft>()
    private var tab = Tab.Tails
    private var scribes = false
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
    private var refreshQuark: (() -> Unit)? = null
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
            background=sheet(false)
            clipToOutline=true
            setPadding(dp(1),dp(1),dp(1),dp(1))
            addOnLayoutChangeListener { _,_,top,_,_,_,_,_,_->glass.belowHeader(top) }
        }
        stage=column()
        dock=column()
        content=column().apply {setPadding(gutter,dp(1),gutter,dp(12))}
        scroll=ScrollView(this).apply {
            addView(content,-1,-2)
            isVerticalScrollBarEnabled=false
            isVerticalFadingEdgeEnabled=true
            setFadingEdgeLength(dp(8))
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
            override fun handleOnBackPressed() { if(!busy) pop() }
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
    private fun sheet(top:Boolean):GradientDrawable {
        val colors=if(top)intArrayOf(0xf31a3249.toInt(),0xee101f35.toInt())
            else intArrayOf(0xb51b304a.toInt(),0x5213253d,0xab102139.toInt())
        return GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,colors).apply {
            cornerRadius=dp(PRISM_RADIUS_DP).toFloat()
            setStroke(dp(1),themeInk.opacity(if(top)78 else 55))
        }
    }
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
        setOnClickListener { if(!busy)action() }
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
    private fun budget(input:EditText,limit:Int):TextView {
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
    private fun opened():Pair<PrismState,Int>{
        val accent=Relic.accent().decodeToString()
        val tint=if(accent.isEmpty())0xff90ead7.toInt() else Color.parseColor(accent)
        return Relic.snapshot() to tint
    }
    private fun enter(profile:Pair<PrismState,Int>){
        state=profile.first
        themeInk=profile.second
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
            state=updated;done(id);glass.pulse()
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
        workspace.background=sheet(false)
        val line=strip().apply {
            setPadding(workspace.paddingLeft+gutter,0,workspace.paddingRight+gutter,0)
        }
        val own=here.view==Screen.QR && here.id==me.arc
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
        line.put(plus().apply {
            isSelected=receive
            if(receive){
                setTextColor(Color.WHITE)
                setShadowLayer(dp(7).toFloat(),0f,0f,themeInk)
                background=GradientDrawable().apply {
                    gradientType=GradientDrawable.RADIAL_GRADIENT
                    gradientRadius=dp(26).toFloat()
                    colors=intArrayOf(themeInk.opacity(112),themeInk.opacity(40),themeInk.opacity(0))
                }
            }
            hit(if(receive)"Close scanner" else "Add"){
                if(receive){
                    if(here.view==Screen.Review)path.removeAt(path.lastIndex)
                    pop()
                }else push(Screen.Scan)
            }
        },iconSlot,dp(54))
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
        revision++
        refreshQuark=null
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
        scanner?.Exit();scanner=null
        closeVault()
        startProjection()
        content.removeAllViews();stage.removeAllViews();dock.removeAllViews()
        stage.setPadding(0,0,0,0)
        dock.setPadding(0,0,0,0);dock.background=null
        scroll.scrollTo(0,0)
        back.isEnabled=path.size>1 || tab!=Tab.Tails
        val clear=loc.view==Screen.Clear
        glass.frost(clear)
        makeHeader()
        workspace.animate().cancel()
        if(clear){
            workspace.animate().alpha(0f).setDuration(180).withEndAction {
                if(here.view==Screen.Clear)workspace.visibility=View.INVISIBLE
            }.start()
        }else{
            workspace.visibility=View.VISIBLE
            if(workspace.alpha<1f)workspace.animate().alpha(1f).setDuration(160).start()
        }
        val projection=loc.view in listOf(Screen.QR,Screen.Shared,Screen.Review)
        scroll.animate().cancel()
        scroll.alpha=if(projection).05f else .32f
        scroll.animate().alpha(1f).setDuration(if(projection)220L else 160L).start()
        val item=find(loc.id)
        when(loc.view){
            Screen.Clear -> Unit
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
                Screen.Invite -> reviewInvite(item)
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
    private fun facetName(name:String)=text(name,19,ink,true).apply {gravity=Gravity.CENTER}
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
            hit("Copy public key "+shortKey(arc)){
                try{
                    getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("Public key",arc))
                    performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK)
                    removeCallbacks(restore)
                    text="Key copied";setTextColor(themeInk)
                    postDelayed(restore,1150)
                }catch(_:RuntimeException){say("Clipboard unavailable.")}
            }
        }
        add(key,2)
        if(ambiguous(arc))label("Another Facet has the same abbreviation. Copy and compare the full keys.",14,warning)
    }
    private fun projection(ref:ScanIdentity,received:Boolean,row:FacetRow?=null){
        val own=row?.arc==me.arc
        val heading=facetHeading(if(own)ref.Name else row?.kind?:ref.Kind,own)
        if(own)heading.hit("Edit Prism name"){push(Screen.Rename)}
        // One feedback label, kept outside the code and its quiet zone.
        val caption=if(own)heading else facetName(ref.Name)
        val nameColor=if(row?.blocked==true)dim else ink
        caption.setTextColor(nameColor)
        val restore=Runnable {caption.text=ref.Name;caption.setTextColor(nameColor)}
        val tile=PublicCode(this,ref.Text,themeInk).apply {
            hit("Copy "+ref.Kind+" QR"){
                runCatching { copyImage() }.onSuccess{
                    performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK)
                    caption.removeCallbacks(restore)
                    caption.text="Copied";caption.setTextColor(themeInk)
                    caption.postDelayed(restore,1350)
                }.onFailure { say("Could not copy this QR.") }
            }
            if(own)colorGesture({themeInk}){c,final->
                color=c;glass.color(c)
                if(final)saveTint(c)
            }
        }
        val side=minOf(dp(294),resources.displayMetrics.widthPixels-dp(52),
            (resources.displayMetrics.heightPixels-dp(470)).coerceAtLeast(dp(202))).coerceAtLeast(dp(120))
        content.addView(tile,LinearLayout.LayoutParams(side,side).apply {gravity=Gravity.CENTER;topMargin=dp(3)})
        if(!own)add(caption,9)
        address(ref.PublicKey,underQr=true)
        if(received){
            val known=find(ref.PublicKey)
            val mismatch=known!=null && !ref.matches(known)
            when{
                mismatch -> label("That address belongs to a different kind of object.",15,warning)
                known?.blocked==true -> label("This address is blocked.",15,warning)
                ref.isLocator && known==null ->
                    label("Address only. Ask for a Scale to open this Worm.",15).apply{gravity=Gravity.CENTER}
                else -> {
                    label(if(known==null)"Tap the address to copy the full key. Verify it before adding."
                        else "Already in Prism as "+known.name,14)
                    add(button("Open in Prism",true){
                        when{
                            known==null -> change({Relic.follow(ref.Text.encodeToByteArray())}){select(find(it)!!)}
                            known.arc==me.arc -> home()
                            else -> select(known)
                        }
                    })
                }
            }
        }else if(own){
            add(button("Crumbs"){authenticate(Vault.Crumbs)})
            add(button("Recover"){authenticate(Vault.Recover)},8)
        }else if(row!=null)relationship(row)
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
        add(action("Pin"))
        add(action("Block"),8)
        if(row.kind=="Scribe" && !row.blocked){
            val excluded=row.info=="Excluded"
            add(button(if(excluded)"Allow in Shell" else "Exclude from Shell"){
                change({Relic.excludeFromShell(row.id,!excluded)}){render()}
            },8)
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
                enter(it);glass.pulse()
            }
        })
        add(button("Start over"){privatePage("Recover");recoverForm()})
    }

    private fun receive(){
        val lens=ScanPage(this){resumed && here.view==Screen.Scan && !isFinishing}
        scanner=lens
        lens.OnRecognized={ if(scanner===lens && here.view==Screen.Scan)push(Screen.Review,ref=it) }
        content.put(lens,h=dp(320),gap=12)
        add(button("Paste",true){lens.PasteQrImage()})
        val input=bounded("Public text",TextBudget.REFERENCE)
        add(button("Review text") {
            val found=ScanProtocol.Recognize(input.text.toString())
            if(found==null)say("Use a Mowsie, Field or Worm reference.") else push(Screen.Review,ref=found)
        })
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

    private fun latest(row:FacetRow)=state.feed.firstOrNull{it.arc==row.arc}?.summary?:"Private Worm"
    // The amount keeps its own line and never competes with the currency name.
    private fun balance(units:Long)=text(group(units),17,themeInk,true).apply{
        textDirection=View.TEXT_DIRECTION_LTR
    }
    private fun group(value:Long)=SaltInput.group(value)
    private val order=compareBy<FacetRow>{when(it.merit){"Pin"->0;"Block"->2;else->1}}
        .thenBy{it.name.lowercase()}
    private fun plus()=text("+",31,themeInk).apply{gravity=Gravity.CENTER}

    // The label and glyph are one tap target. Full-width actions reserve
    // matching space on both sides so the word itself is centered.
    private fun addAction(caption:String,compact:Boolean=false,action:()->Unit)=strip().apply {
        background=pane()
        minimumHeight=dp(49)
        val label=text(caption,16,themeInk,true).apply{gravity=Gravity.CENTER}
        if(compact){
            label.setPadding(dp(12),0,0,0)
            put(label,-2)
        }else{
            put(View(context),iconSlot,1)
            flex(label)
        }
        // Scale sits inside a card, so account for the card's end padding.
        put(plus().apply{importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO},
            if(compact)iconSlot-2*cardEnd else iconSlot)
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
    private fun card(row:FacetRow,detail:Boolean=false,pick:(()->Unit)?=null){
        val bar=facetBar(row,detail)
        val body=facetBody().apply{
            val field=row.kind=="Field"
            val caption=if(detail && field && row.held!=null)row.currency else row.name
            put(text(caption,18,nameInk(row),true))
            when{
                row.blocked -> Unit
                field && row.held!=null -> put(balance(row.held))
                field -> put(text("Awaiting state",14,dim))
                row.person -> put(keyLabel(row.arc))
                !detail -> put(text(latest(row),14,dim).apply{maxLines=1;ellipsize=TextUtils.TruncateAt.END})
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
        if(!detail){add(bar);return}
        when{
            row.kind=="Worm" -> bar.put(addAction("Scale",compact=true){push(Screen.Scale,row.arc)},-2)
            row.kind=="Field" && routed -> bar.put(button("Sync"){
                work({Relic.sync(row.id)}){say("Sync requested")}
            },dp(66))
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
        change({Relic.reserve(row.id,reserve)}){
            render()
            if(!reserve)say(if(arc in state.shell.seats)"Still pinned · Now transient" else "Seat released · Still pinned")
        }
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
            put(text(row.name,if(member)16 else 17,nameInk(row),true).apply {maxLines=1;ellipsize=TextUtils.TruncateAt.END})
            val status=state.shell.status(row,link.isNotEmpty())
            put(text(status,13,dim))
            hit("Open "+row.name+", "+status){push(Screen.QR,row.arc)}
        }
        card.flex(body)
        if(!row.blocked && row.info!="Excluded"){
            val action=if(reserved)"Release "+row.name+" and keep pinned" else "Choose "+row.name+" for Shell"
            card.put(text(if(reserved)"−" else "+",29,themeInk,true).apply{
                gravity=Gravity.CENTER
                hit(action){moveScribe(row.arc,!reserved)}
            },iconSlot-2*cardEnd,dp(49))
        }
        return card
    }

    private fun scribeShell(list:List<FacetRow>){
        val shell=state.shell
        val inside=column().apply{
            background=pane(0x99102238.toInt(),themeInk.opacity(125))
            setPadding(0,0,0,dp(8))
        }
        val top=strip()
        fun resize(delta:Int,title:String)=button(if(delta<0)"‹" else "›"){
            change({Relic.resizeShell(shell.capacity+delta)}){render()}
        }.apply{
            contentDescription=title
            isEnabled=if(delta<0)shell.capacity>maxOf(1,shell.seats.values.count{it}) else shell.capacity<10
            if(!isEnabled)alpha=.35f
            background=null;textSize=25f
        }
        top.put(resize(-1,"Fewer Shell seats"),iconSlot)
        top.flex(text("Shell  ·  "+shell.count+"/"+shell.capacity,18,themeInk,true).apply{gravity=Gravity.CENTER})
        top.put(resize(1,"More Shell seats"),iconSlot)
        inside.put(top)
        if(shell.count==0)inside.put(text("Add Scribes",15,dim).apply{gravity=Gravity.CENTER},-1,dp(44))
        list.filter{it.arc in shell.seats}.sortedByDescending{shell.reserved(it.arc)}
            .forEach{inside.put(scribeCard(it),gap=4)}
        add(inside)
        for(s in state.stock)add(button("Add "+s.name+" to Shell"){
            change({Relic.pinDefault(s.arc.encodeToByteArray())}){render()}
        },gap=6)
        list.filter{it.arc !in shell.seats}.forEach{add(scribeCard(it),gap=8)}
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
                        if(ref==null)event(item.text,name,own)
                        else add(sharedCard(ref,sender=name,own=own))
                    }
                    scroll.doOnNextLayout { if(serial==revision)scroll.scrollTo(0,returnY?:content.height) }
                }.onFailure{label("Unable to load Tails.")}
            }
        }
        composer(row,worm)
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
        if(!text.startsWith("Field:") && !text.startsWith("Mowsie:"))return null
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
            line.flex(composerButton(recipient.name+"\n"+recipient.shortArc){push(Screen.Recipient,row.arc)},dp(50))
            line.put(View(this),dp(6),1)
            line.flex(composerButton(units?.let{group(it)}?:"Amount",units==null,true){
                push(Screen.Amount,row.arc)
            },dp(50))
            dock.put(line)
            if(units==null)return
            QuarkSelection(row,recipient,units)
        }
        val input=edit(if(worm)"Feed…" else "Message · optional",initial=d.body)
        val count=budget(input,if(worm)TextBudget.WORM else TextBudget.QUARK)
        val line=strip()
        val slot=FrameLayout(this).apply {addView(input,-1,-2)}
        var attachment:ScanIdentity?=null
        val paste=if(worm)plus().apply{
            background=pane()
            hit("Paste into Worm"){
                if(attachment==null)pasteFeed(input) else input.text.clear()
            }
        }else null
        fun preview(value:String){
            if(!worm || paste==null)return
            val ref=feedReference(value)
            if(ref==attachment)return
            attachment=ref
            // A typed Facet is a whole message, never a caption or grant of access.
            if(slot.childCount>1)slot.removeViewAt(1)
            if(ref==null){
                paste.text="+";paste.contentDescription="Paste into Worm"
                input.visibility=View.VISIBLE;count.visibility=View.VISIBLE
            }else{
                getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(root.windowToken,0)
                paste.text="−";paste.contentDescription="Remove Facet"
                input.visibility=View.GONE;count.visibility=View.GONE
                slot.addView(sharedCard(ref,true),-1,-2)
            }
        }
        input.doAfterTextChanged{d.body=it.toString();preview(d.body)}
        preview(d.body)
        line.flex(slot)
        slot.addOnLayoutChangeListener{_,left,_,_,_,_,_,_,_->
            count.setPadding(left+input.paddingLeft,0,0,0)
        }
        line.put(View(this),dp(6),1)
        val drawn=revision
        val send=button("➤",true){
            if(payment!=null){
                // Only the visible draft can authorize a payment, never a stale click.
                if(!resumed || drawn!=revision || drafts[row.arc]!==d ||
                    d.recipient!=payment.recipient.arc || d.amount!=payment.units)return@button
                payment.unavailable(state,routed)?.let{say(it);return@button}
                sendQuark(payment,d.body.encodeToByteArray())
                return@button
            }
            if(d.body.isBlank())return@button
            val message=attachment?.Text?:d.body
            val bytes=message.encodeToByteArray()
            change({Relic.note(row.id,bytes)}){
                d.body="";render()
                say(if(!routed)"Saved locally" else "Local Tail saved · Receipt unconfirmed")
            }
        }
        if(payment==null)send.contentDescription="Feed Worm"
        else {
            send.contentDescription="Send Quark: "+group(payment.units)+" "+row.currency+" to "+payment.recipient.name
            val notice=text("",13,warning)
            dock.put(notice)
            // Keep the route and balance current without closing a focused memo editor.
            refreshQuark={
                val problem=payment.unavailable(state,routed)
                send.isEnabled=problem==null
                send.alpha=if(problem==null)1f else .45f
                val message=problem ?: when {
                    ambiguous(payment.recipient.arc) || ambiguous(row.arc) ->
                        "Matching short addresses. Check the full keys in Facets."
                    link=="remembered" -> "Last known route only · No live heartbeat"
                    else -> null
                }
                notice.text=message
                notice.visibility=if(message==null)View.GONE else View.VISIBLE
            }
            refreshQuark?.invoke()
        }
        line.put(send,iconSlot,dp(50))
        if(paste!=null){
            line.put(View(this),dp(6),1)
            line.put(paste,iconSlot,dp(50))
        }
        dock.put(line,gap=if(worm)0 else 6);dock.put(count,gap=2)
        input.setOnFocusChangeListener{_,focus->
            if(focus)scroll.postDelayed({if(input.hasFocus())scroll.scrollTo(0,content.height)},280)
        }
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
            glass.pulse()
            say(if(updated.isSuccess)"Admitted locally · Receipt unconfirmed"
                else "Quark admitted. Check Tails before sending again.")
        }
    }
    private fun pick(row:FacetRow) {
        val scale=here.view==Screen.Scale
        title(if(scale)"Scale · "+row.name else "Recipient")
        val list=state.rows.filter{it.person && !it.blocked}.sortedWith(order)
        if(list.isEmpty())label("Use + to add a Mowsie first.")
        list.forEach{target->card(target){
            val d=draft(row)
            d.recipient=target.arc
            if(scale)push(Screen.Invite,row.arc) else pop()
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
    private fun reviewCard(row:FacetRow){
        val bar=facetBar(row,true)
        bar.flex(facetBody().apply {
            put(text(row.name,18,ink,true))
            if(row.person)put(keyLabel(row.arc))
        })
        bar.put(text("→",24,themeInk).apply{gravity=Gravity.CENTER},dp(39))
        bar.hit("Inspect "+row.name){push(Screen.QR,row.arc)}
        add(bar)
    }
    private fun reviewInvite(row:FacetRow){
        val d=draft(row)
        val target=find(d.recipient)
        title("Share Worm access?")
        if(target==null || !target.person){
            label("Recipient unavailable.");add(button("Back"){pop()});return
        }
        reviewCard(row)
        reviewCard(target)
        label("A Scale grants access to the private Worm, including retained messages. Verify the recipient.")
        val unavailable=when{
            row.blocked || target.blocked -> "Blocked Facet. Nothing has been sent."
            !routed -> "Review only · No Scribe route. Nothing has been sent."
            else -> null
        }
        if(ambiguous(target.arc) || ambiguous(row.arc))
            label("Two keys share an abbreviation. Copy and compare full keys before proceeding.",14,warning)
        if(unavailable!=null)label(unavailable,14,warning)
        else if(link=="remembered")label("Last known route only. No live heartbeat. Receipt is not confirmed.",14,warning)
        else label("Check the recipient before sending. Local admission does not confirm delivery.",14)
        val confirm=button("Send Scale",true){
            // Selection and authorization use the full identifiers, never labels.
            if(unavailable!=null || !routed || find(target.arc)?.blocked!=false ||
                find(row.arc)?.blocked!=false || d.recipient!=target.arc){
                say("Check the Facets and Shell again.");return@button
            }
            change({Relic.scale(row.id,target.id)}){
                select(find(row.arc)!!)
                say("Scale dispatched · Receipt unconfirmed")
            }
        }
        if(unavailable!=null){confirm.isEnabled=false;confirm.alpha=.45f}
        add(confirm)
        add(button("Back"){pop()})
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
                val result=runCatching {Relic.poll().decodeToString() to Relic.snapshot()}
                main.post {
                    if(isDestroyed || generation!=token || link.isEmpty())return@post
                    result.onFailure {
                        // Never replay a send. Retry only the foreground receive loop.
                        pauseProjection()
                        main.postDelayed({startProjection()},2000)
                    }
                    result.onSuccess { (next,projection) ->
                        if(!busy && version==revision && (projection!=state || next!=link)){
                            val animated=projection.feed!=state.feed
                            link=next;state=projection
                            if(here.view in listOf(Screen.List,Screen.Object,Screen.Invite)
                                && !content.hasFocus() && !dock.hasFocus()){
                                val offset=scroll.scrollY
                                render()
                                scroll.post {scroll.scrollTo(0,offset)}
                            }else refreshQuark?.invoke()
                            if(animated)glass.pulse()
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
        refreshQuark?.invoke()
        main.removeCallbacks(pump)
        worker.execute {runCatching{Relic.pauseProjection()}.onFailure{
            main.post {if(!isDestroyed)say("Check local storage. Could not finish saving.")}
        }}
    }
    override fun onPause(){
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
