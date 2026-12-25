#include <iostream>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
using namespace std;

int main() {
    int sockfd;
    sockfd =socket(AF_INET,SOCK_STREAM,0);
    sockaddr_in server_addr{};
    server_addr.sin_family =AF_INET;
    server_addr.sin_port= htons(5000);
    server_addr.sin_addr.s_addr =INADDR_ANY;

    connect(sockfd,(sockaddr*)&server_addr,sizeof(server_addr));

    string msg = "Hi from c";
    send(sockfd,msg.c_str(),msg.size()+1,0);

    char buffer[100] = {};
    recv(sockfd, buffer, sizeof(buffer), 0);

    cout<< "from s: "<<buffer<<endl;
    close(sockfd);
    return 0;
}