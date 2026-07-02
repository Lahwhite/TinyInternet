#include "layers/application.h"

int main() {
    HttpServer server(8080);
    server.run();
    return 0;
}