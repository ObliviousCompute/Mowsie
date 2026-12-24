// Optional desktop companion. No GTK dependency in the terminal application.
#include <gtk/gtk.h>
#include "Relic/Inlay/Hex/Hex.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

namespace {
char text[4097];
int ready=-1;
bool started=false;

void Transfer(GtkWindow* window){
    if(started || (window && !gtk_window_is_active(window)))return;
    started=true;
    auto* display=gdk_display_get_default();
    auto* clipboard=gdk_display_get_clipboard(display);
    if(ready<0){
        gdk_clipboard_read_text_async(clipboard,nullptr,[](GObject* source,GAsyncResult* result,gpointer){
            char* value=gdk_clipboard_read_text_finish(GDK_CLIPBOARD(source),result,nullptr);
            if(!value)std::exit(1);
            const auto size=std::strlen(value);
            const bool ok=size<sizeof(text) && std::fwrite(value,1,size,stdout)==size;
            g_free(value);
            std::exit(ok?0:1);
        },nullptr);
        return;
    }
    // Stay alive only while supplying this selection, like wl-copy or xclip.
    gdk_clipboard_set_text(clipboard,text);
    gdk_display_sync(display);
    if(!gdk_clipboard_is_local(clipboard))std::exit(1);
    g_signal_connect(clipboard,"changed",G_CALLBACK(+[](GdkClipboard* cb,gpointer){
        if(!gdk_clipboard_is_local(cb))std::exit(0);
    }),nullptr);
    if(window)gtk_widget_set_visible(GTK_WIDGET(window),false);
    ::ualarm(0,0);
    if(write(ready,"1",1)!=1)std::exit(1);
    close(ready);
}
}

int main(int argc,char** argv){
    if(argc!=2)return 1;
    // Do not keep a terminal, socket or profile lock open for the selection.
    close_range(3,~0U,0);
    if(std::strcmp(argv[1],"copy")==0){
        const auto n=std::fread(text,1,sizeof(text),stdin);
        if(!n || n==sizeof(text) || !g_utf8_validate(text,static_cast<gssize>(n),nullptr))return 1;
        int status[2];
        if(pipe(status)<0)return 1;
        const auto child=fork();
        if(child<0)return 1;
        if(child){
            close(status[1]);
            char byte;
            return read(status[0],&byte,1)==1?0:1;
        }
        close(status[0]);
        ready=status[1];
        setsid();
        std::freopen("/dev/null","r",stdin);
        std::freopen("/dev/null","w",stdout);
    }else if(std::strcmp(argv[1],"paste")!=0)return 1;

    constexpr auto timeout=std::chrono::duration_cast<std::chrono::microseconds>(Relic::Hex::Flux<5>);
    static_assert(timeout<std::chrono::seconds{1});
    ::ualarm(static_cast<useconds_t>(timeout.count()),0);
    // X11 (including XWayland) can access the selection without a surface.
    if(!std::getenv("GDK_BACKEND"))g_setenv("GDK_BACKEND","x11,wayland",false);
    if(!gtk_init_check())return 1;
    if(g_type_is_a(G_OBJECT_TYPE(gdk_display_get_default()),g_type_from_name("GdkWaylandDisplay"))){
        // Native Wayland requires focus. Only present on an explicit user action.
        auto* window=GTK_WINDOW(gtk_window_new());
        gtk_window_set_decorated(window,false);
        gtk_window_set_default_size(window,1,1);
        gtk_widget_set_opacity(GTK_WIDGET(window),0.01);
        g_signal_connect(window,"notify::is-active",G_CALLBACK(+[](GtkWindow* w,GParamSpec*,gpointer){Transfer(w);}),nullptr);
        gtk_window_present(window);
    }else Transfer(nullptr);
    for(;;)g_main_context_iteration(nullptr,true);
}
