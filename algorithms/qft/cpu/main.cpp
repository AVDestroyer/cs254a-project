#include "sim.h"
#include <iostream>

int main(int argc, char** argv) {
    std::cout << "currently does not accept any flags" << std::endl;
    QftSimulator sim({});
    sim.run(10);
    return 0;
}
