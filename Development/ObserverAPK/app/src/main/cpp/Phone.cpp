#include <jni.h>
#include "Session.hpp"
#include <mutex>

namespace {
std::unique_ptr<Phone::Session> session;
std::mutex guard;

// Standard UTF-8 bytes throughout. JNI's modified UTF-8 changes four-byte names.
std::string readBytes(JNIEnv* e,jbyteArray data,jsize limit=4096) {
    const auto n=e->GetArrayLength(data);
    Phone::Require(n<=limit,"Input is too long.");
    std::string result(n,'\0');
    if(n)e->GetByteArrayRegion(data,0,n,reinterpret_cast<jbyte*>(result.data()));
    return result;
}
jbyteArray bytes(JNIEnv* e,const std::string& text) {
    const auto n=static_cast<jsize>(text.size());
    auto result=e->NewByteArray(n);
    if(result && n)e->SetByteArrayRegion(result,0,n,reinterpret_cast<const jbyte*>(text.data()));
    return result;
}
jobjectArray list(JNIEnv* e,const std::vector<std::string>& items) {
    auto result=e->NewObjectArray(static_cast<jsize>(items.size()),e->FindClass("[B"),nullptr);
    if(!result)return nullptr;
    jsize index=0;
    for(const auto& text:items){
        auto value=bytes(e,text);
        if(!value)return nullptr;
        e->SetObjectArrayElement(result,index++,value);
        e->DeleteLocalRef(value);
        if(e->ExceptionCheck())return nullptr;
    }
    return result;
}
template<class F> auto call(JNIEnv* e,F fn)->decltype(fn()) {
    try{
        std::lock_guard lock(guard);
        return fn();
    }catch(const std::invalid_argument& err){
        e->ThrowNew(e->FindClass("java/lang/IllegalArgumentException"),err.what());
    }catch(...){
        // Never pass native paths, profile contents or cryptographic details to Java.
        e->ThrowNew(e->FindClass("java/lang/IllegalStateException"),"Relic could not complete the operation. Reopen the app and check local storage.");
    }
    return nullptr;
}
Phone::Session& active(){
    if(!session)throw std::logic_error("No open session");
    return *session;
}
}
#define JNI(name) Java_com_mowsie_app_Relic_##name
extern "C" {
JNIEXPORT jbyteArray JNICALL JNI(canonical)(JNIEnv* e,jobject,jbyteArray input){
    return call(e,[&]{return bytes(e,Phone::Public(readBytes(e,input)));});
}
JNIEXPORT jbyteArray JNICALL JNI(open)(JNIEnv* e,jobject,jbyteArray dir,jbyteArray name,jbyteArray stock,jbyteArray legacy){
    return call(e,[&]{
        auto next=Phone::Profiles::Open(readBytes(e,dir),readBytes(e,name),readBytes(e,stock,1024*1024),readBytes(e,legacy));
        if(!next)return bytes(e,"");
        session.swap(next);
        return bytes(e,session->Rows().front().Share);
    });
}
JNIEXPORT jbyteArray JNICALL JNI(crumbs)(JNIEnv* e,jobject){
    return call(e,[&]{
        Phone::Phrase words;
        active().Reveal(words);
        return bytes(e,words.text);
    });
}
JNIEXPORT jbyteArray JNICALL JNI(inspect)(JNIEnv* e,jobject,jbyteArray input){
    return call(e,[&]{
        Phone::Phrase words{readBytes(e,input)};
        return bytes(e,Phone::Inspect(words.text));
    });
}
JNIEXPORT jbyteArray JNICALL JNI(recover)(JNIEnv* e,jobject,jbyteArray dir,jbyteArray input,jbyteArray expected,jbyteArray stock){
    return call(e,[&]{
        Phone::Phrase words{readBytes(e,input)};
        Phone::Profiles::Recover(session,readBytes(e,dir),words.text,readBytes(e,expected),readBytes(e,stock,1024*1024));
        return bytes(e,active().Arc());
    });
}
JNIEXPORT jint JNICALL JNI(flux)(JNIEnv*,jobject){
    std::lock_guard lock(guard);
    return session?static_cast<jint>(session->Flux()):2;
}
JNIEXPORT jbyteArray JNICALL JNI(saveFlux)(JNIEnv* e,jobject,jint level){
    return call(e,[&]{active().SaveFlux(level);return bytes(e,"");});
}
JNIEXPORT jint JNICALL JNI(lights)(JNIEnv*,jobject){
    std::lock_guard lock(guard);
    return session?session->Lights():0;
}
JNIEXPORT jbyteArray JNICALL JNI(accent)(JNIEnv* e,jobject){
    return call(e,[&]{return bytes(e,active().Accent());});
}
JNIEXPORT jbyteArray JNICALL JNI(saveAccent)(JNIEnv* e,jobject,jbyteArray color){
    return call(e,[&]{active().SaveAccent(readBytes(e,color));return bytes(e,active().Accent());});
}
JNIEXPORT jobjectArray JNICALL JNI(offers)(JNIEnv* e,jobject){
    return call(e,[&]{return list(e,active().Offers());});
}
JNIEXPORT jbyteArray JNICALL JNI(pinDefault)(JNIEnv* e,jobject,jbyteArray id){
    return call(e,[&]{active().PinDefault(Phone::Key(readBytes(e,id)));return bytes(e,"");});
}
JNIEXPORT jobjectArray JNICALL JNI(shell)(JNIEnv* e,jobject){
    return call(e,[&]{return list(e,active().Shell());});
}
JNIEXPORT jbyteArray JNICALL JNI(reserve)(JNIEnv* e,jobject,jbyteArray id,jboolean value){
    return call(e,[&]{active().Reserve(Phone::Key(readBytes(e,id)),value==JNI_TRUE);return bytes(e,"");});
}
JNIEXPORT jbyteArray JNICALL JNI(excludeFromShell)(JNIEnv* e,jobject,jbyteArray id,jboolean value){
    return call(e,[&]{active().ExcludeFromShell(Phone::Key(readBytes(e,id)),value==JNI_TRUE);return bytes(e,"");});
}
JNIEXPORT jbyteArray JNICALL JNI(resizeShell)(JNIEnv* e,jobject,jint slots){
    return call(e,[&]{active().ResizeShell(slots);return bytes(e,"");});
}
JNIEXPORT jobjectArray JNICALL JNI(rows)(JNIEnv* e,jobject){
    return call(e,[&]{
        std::vector<std::string> result;
        for(const auto& r:active().Rows())
            result.insert(result.end(),{r.Kind,r.Name,r.Arc,r.Info,r.Share,r.ModeName,r.Currency,r.Held,r.Mass,r.Continuum});
        return list(e,result);
    });
}
JNIEXPORT jbyteArray JNICALL JNI(follow)(JNIEnv* e,jobject,jbyteArray input){
    return call(e,[&]{return bytes(e,active().Follow(readBytes(e,input)));});
}
JNIEXPORT jbyteArray JNICALL JNI(worm)(JNIEnv* e,jobject,jbyteArray name){
    return call(e,[&]{return bytes(e,active().Worm(readBytes(e,name)));});
}
JNIEXPORT jbyteArray JNICALL JNI(field)(JNIEnv* e,jobject,jbyteArray name,jbyteArray currency,jlong supply){
    return call(e,[&]{return bytes(e,active().Field(readBytes(e,name),readBytes(e,currency),supply));});
}
JNIEXPORT jbyteArray JNICALL JNI(note)(JNIEnv* e,jobject,jbyteArray id,jbyteArray text){
    return call(e,[&]{
        const auto arc=readBytes(e,id);
        active().Note(Phone::Key(arc),readBytes(e,text));
        return bytes(e,arc);
    });
}
JNIEXPORT jobjectArray JNICALL JNI(tails)(JNIEnv* e,jobject,jbyteArray id){
    return call(e,[&]{return list(e,active().Tails(Phone::Key(readBytes(e,id)),true));});
}
JNIEXPORT jobjectArray JNICALL JNI(feed)(JNIEnv* e,jobject){
    return call(e,[&]{return list(e,active().Feed(true));});
}
JNIEXPORT jbyteArray JNICALL JNI(rename)(JNIEnv* e,jobject,jbyteArray name){
    return call(e,[&]{ active().Rename(readBytes(e,name)); return bytes(e,""); });
}
JNIEXPORT jbyteArray JNICALL JNI(merit)(JNIEnv* e,jobject,jbyteArray id,jbyteArray mode){
    return call(e,[&]{ active().Merit(Phone::Key(readBytes(e,id)),readBytes(e,mode));return bytes(e,""); });
}
JNIEXPORT jbyteArray JNICALL JNI(pauseProjection)(JNIEnv* e,jobject){
    return call(e,[&]{ active().Disconnect();return bytes(e,""); });
}
JNIEXPORT jbyteArray JNICALL JNI(poll)(JNIEnv* e,jobject){
    return call(e,[&]{ active().Foreground();active().Poll();return bytes(e,active().Link()); });
}
JNIEXPORT jbyteArray JNICALL JNI(purge)(JNIEnv* e,jobject,jbyteArray id,jint cusp){
    return call(e,[&]{ active().Purge(Phone::Key(readBytes(e,id)),cusp);return bytes(e,""); });
}
JNIEXPORT jbyteArray JNICALL JNI(sync)(JNIEnv* e,jobject,jbyteArray id){
    return call(e,[&]{ active().Sync(Phone::Key(readBytes(e,id)));return bytes(e,""); });
}
JNIEXPORT jbyteArray JNICALL JNI(scale)(JNIEnv* e,jobject,jbyteArray id,jbyteArray to){
    return call(e,[&]{ active().Scale(Phone::Key(readBytes(e,id)),Phone::Key(readBytes(e,to)));return bytes(e,""); });
}
// Display hint only. Submit rechecks the actual frontier before signing.
JNIEXPORT jint JNICALL JNI(memoLimit)(JNIEnv* e,jobject,jbyteArray field,jbyteArray to){
    try{
        std::lock_guard lock(guard);
        return static_cast<jint>(active().MemoLimit(Phone::Key(readBytes(e,field)),Phone::Key(readBytes(e,to))));
    }catch(...){return Core::GluonTextBytes;}
}
JNIEXPORT jbyteArray JNICALL JNI(send)(JNIEnv* e,jobject,jbyteArray field,jbyteArray to,jlong amount,jbyteArray text){
    return call(e,[&]{ active().Send(Phone::Key(readBytes(e,field)),Phone::Key(readBytes(e,to)),amount,readBytes(e,text));return bytes(e,""); });
}
}
