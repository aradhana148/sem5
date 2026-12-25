#include <iostream>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
using namespace std;

int main() {
    int server_fd,client_fd;
    server_fd=socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in server_addr{};
    server_addr.sin_family =AF_INET;
    server_addr.sin_port= htons(5000);
    server_addr.sin_addr.s_addr =INADDR_ANY;

    bind(server_fd,(sockaddr*)&server_addr,sizeof(server_addr));
    listen(server_fd, 5);

    client_fd=accept(server_fd, nullptr, nullptr);

    char buffer[100] = {};
    recv(client_fd, buffer, sizeof(buffer), 0);
    cout<<"from c: "<< buffer<<endl;

    string reply ="Hi from s";
    send(client_fd,reply.c_str(),reply.size()+1,0);

    close(client_fd);
    close(server_fd);
    return 0;
}