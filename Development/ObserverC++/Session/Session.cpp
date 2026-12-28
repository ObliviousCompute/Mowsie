#include "ObserverC++/Session/Session.hpp"
#include "ObserverC++/Lens/Shared.hpp"
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <csignal>
#include <cstring>
#include <openssl/sha.h>
#include <openssl/crypto.h>

namespace Mowsie {
namespace {
volatile std::sig_atomic_t Stop=0;
void Signal(int){Stop=1;}
struct Fd {
    int Value=-1;
    explicit Fd(int fd=-1):Value(fd){}
    ~Fd(){if(Value>=0)close(Value);}
    Fd(const Fd&)=delete;
    Fd& operator=(const Fd&)=delete;
};
int Socket(){return socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);}
sockaddr_un Address(const std::filesystem::path& root){
    sockaddr_un address{};address.sun_family=AF_UNIX;
    const auto path=(root/".observer.sock").string();
    if(path.size()>=sizeof(address.sun_path))throw std::runtime_error("Relic configuration path is too long for local attachment");
    std::memcpy(address.sun_path,path.c_str(),path.size()+1);return address;
}
int Connect(const sockaddr_un& address){
    Fd fd(Socket());if(fd.Value<0)throw std::runtime_error("cannot open attachment socket");
    if(connect(fd.Value,reinterpret_cast<const sockaddr*>(&address),sizeof(address))<0){
        if(errno==ENOENT||errno==ECONNREFUSED)return -1;
        throw std::runtime_error("cannot connect to Relic");
    }
    const int result=fd.Value;fd.Value=-1;return result;
}
void Reply(int fd,char value){(void)send(fd,&value,1,MSG_NOSIGNAL);}
}
Session::Session(int listener,const std::array<unsigned char,32>& proof):Listener(listener),Proof(proof){
    Null=open("/dev/null",O_RDWR|O_CLOEXEC);
    if(Null<0)throw std::runtime_error("cannot open /dev/null");
}
Session::~Session(){Detach();OPENSSL_cleanse(Proof.data(),Proof.size());if(Null>=0)close(Null);}
bool Session::Stopping(){return Stop!=0;}
void Session::Detach(){
    if(Client<0)return;
    Canvas::Reset();
    dup2(Null,STDIN_FILENO);dup2(Null,STDOUT_FILENO);
    close(Client);Client=-1;
}
void Session::Update(){
    if(Client>=0){
        char byte;const auto n=recv(Client,&byte,1,MSG_PEEK|MSG_DONTWAIT);
        if(n>=0 || (errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR))Detach();
    }
    pollfd ready{Listener,POLLIN,0};
    if(poll(&ready,1,0)<=0 || !(ready.revents&POLLIN))return;
    Fd incoming(accept4(Listener,nullptr,nullptr,SOCK_CLOEXEC));
    if(incoming.Value<0)return;
    ucred peer{};socklen_t length=sizeof(peer);
    if(getsockopt(incoming.Value,SOL_SOCKET,SO_PEERCRED,&peer,&length)<0 || peer.uid!=geteuid())return;
    pollfd packet{incoming.Value,POLLIN,0};
    if(WaitUntil(&packet,1,Clock::now()+Flux<5>)<=0)return;
    std::array<char,4096> bytes{};
    alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int))]{};
    iovec io{bytes.data(),bytes.size()};msghdr msg{};
    msg.msg_iov=&io;msg.msg_iovlen=1;msg.msg_control=control;msg.msg_controllen=sizeof(control);
    const auto n=recvmsg(incoming.Value,&msg,MSG_CMSG_CLOEXEC);
    Fd tty;
    for(auto* c=CMSG_FIRSTHDR(&msg);c;c=CMSG_NXTHDR(&msg,c)){
        if(c->cmsg_level==SOL_SOCKET&&c->cmsg_type==SCM_RIGHTS){
            const auto count=(c->cmsg_len-CMSG_LEN(0))/sizeof(int);
            for(std::size_t i=0;i<count;++i){int fd;std::memcpy(&fd,CMSG_DATA(c)+i*sizeof(int),sizeof(fd));
                if(tty.Value<0)tty.Value=fd;else close(fd);}
        }
    }
    if(n!=33 || (msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC)) || tty.Value<0 || !isatty(tty.Value)){Reply(incoming.Value,'X');return;}
    if(CRYPTO_memcmp(bytes.data()+1,Proof.data(),Proof.size())!=0){Reply(incoming.Value,'P');return;}
    OPENSSL_cleanse(bytes.data(),bytes.size());
    if(Attached()){Reply(incoming.Value,'B');return;}
    // Open a new nonblocking file description. A stalled terminal must not stall computation.
    Fd terminal(open(("/proc/self/fd/"+std::to_string(tty.Value)).c_str(),O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC));
    if(terminal.Value<0 || dup2(terminal.Value,STDIN_FILENO)<0 || dup2(terminal.Value,STDOUT_FILENO)<0){
        dup2(Null,STDIN_FILENO);dup2(Null,STDOUT_FILENO);return;
    }
    std::cout.clear();Canvas::Reset();
    Client=incoming.Value;incoming.Value=-1;Reply(Client,'A');
}
int AttachRelic(const std::filesystem::path& root,
                   std::span<const unsigned char> entropy,const std::function<void(Session&)>& start){
    if(entropy.size()!=16)throw std::runtime_error("An unlocked Crumb is required");
    std::array<unsigned char,32> proof{};
    SHA256(entropy.data(),entropy.size(),proof.data());
    struct WipeProof{std::array<unsigned char,32>& p;~WipeProof(){OPENSSL_cleanse(p.data(),p.size());}} wipe{proof};
    const auto address=Address(root);
    Fd client(Connect(address));
    if(client.Value<0){
        Fd lock(open((root/".observer.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600));
        if(lock.Value<0)throw std::runtime_error("cannot lock Relic profile");
        if(flock(lock.Value,LOCK_EX|LOCK_NB)<0){
            client.Value=Connect(address);
            if(client.Value<0)throw std::runtime_error("Relic is starting or stopping; reopen Mowsie");
        }else{
            // No other owner can bind this path while the lock is held.
            unlink(address.sun_path);
            Fd listener(Socket());
            if(listener.Value<0 || bind(listener.Value,reinterpret_cast<const sockaddr*>(&address),sizeof(address))<0 ||
               chmod(address.sun_path,0600)<0 || listen(listener.Value,4)<0)
                throw std::runtime_error("cannot listen for local Observer attachments");
            const pid_t pid=fork();
            if(pid<0){unlink(address.sun_path);throw std::runtime_error("cannot start Relic");}
            if(pid==0){
                if(setsid()<0)_exit(1);
                std::signal(SIGHUP,SIG_IGN);std::signal(SIGPIPE,SIG_IGN);
                std::signal(SIGTERM,Signal);std::signal(SIGINT,Signal);
                Fd null(open("/dev/null",O_RDWR));
                if(null.Value<0)_exit(1);
                for(int i=0;i<3;++i)dup2(null.Value,i);
                Fd log(open((root/".observer.log").c_str(),O_CREAT|O_WRONLY|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600));
                if(log.Value>=0)dup2(log.Value,STDERR_FILENO);
                const auto pidText=std::to_string(getpid())+"\n";
                if(ftruncate(lock.Value,0)==0)(void)pwrite(lock.Value,pidText.data(),pidText.size(),0);
                int status=0;
                try{Session session(listener.Value,proof);OPENSSL_cleanse(proof.data(),proof.size());start(session);}
                catch(const std::exception& e){std::cerr<<e.what()<<'\n';status=1;}
                catch(...){status=1;}
                unlink(address.sun_path);_exit(status);
            }
            client.Value=Connect(address);
            if(client.Value<0)throw std::runtime_error("Relic failed to start");
        }
    }
    struct sigaction action{},previousInt{},previousTerm{},previousHup{};
    action.sa_handler=Signal;sigemptyset(&action.sa_mask);
    sigaction(SIGINT,&action,&previousInt);sigaction(SIGTERM,&action,&previousTerm);sigaction(SIGHUP,&action,&previousHup);
    struct Signals{struct sigaction& i;struct sigaction& t;struct sigaction& h;~Signals(){sigaction(SIGINT,&i,nullptr);sigaction(SIGTERM,&t,nullptr);sigaction(SIGHUP,&h,nullptr);}} signals{previousInt,previousTerm,previousHup};
    RawTerminal terminal;
    std::cout<<"\033[?2004h\033[?1000h\033[?1006h"<<std::flush;
    struct MouseOff{~MouseOff(){std::cout<<"\033[?2026l\033[?2004l\033[?1006l\033[?1000l"<<std::flush;}} mouse;
    std::string request="L";
    request.append(reinterpret_cast<const char*>(proof.data()),proof.size());
    alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int))]{};
    iovec io{const_cast<char*>(request.data()),request.size()};msghdr msg{};
    msg.msg_iov=&io;msg.msg_iovlen=1;msg.msg_control=control;msg.msg_controllen=sizeof(control);
    auto* c=CMSG_FIRSTHDR(&msg);c->cmsg_level=SOL_SOCKET;c->cmsg_type=SCM_RIGHTS;c->cmsg_len=CMSG_LEN(sizeof(int));
    const int tty=STDIN_FILENO;std::memcpy(CMSG_DATA(c),&tty,sizeof(tty));
    const auto sent=sendmsg(client.Value,&msg,MSG_NOSIGNAL);
    OPENSSL_cleanse(request.data(),request.size());
    if(sent<0)throw std::runtime_error("cannot attach Observer");
    char result=0;
    if(recv(client.Value,&result,1,0)!=1 || result!='A'){
        if(Stop)return 0;
        if(result=='B')throw std::runtime_error("Relic already has an attached Observer");
        if(result=='P')throw std::runtime_error("Crumb authentication did not match the running Relic");
        if(result=='X')throw std::runtime_error("Invalid local attachment request");
        throw std::runtime_error("Relic failed during startup; check .observer.log in the Observer configuration directory");
    }
    // The worker owns input while attached. Client death closes this control socket.
    while(!Stop&&recv(client.Value,&result,1,0)<0&&errno==EINTR){}
    return 0;
}
}
