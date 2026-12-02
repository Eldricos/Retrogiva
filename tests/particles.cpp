// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/particles.h"
#include <iostream>
int main(){std::string error;if(!retrogiva::particles::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"PARTICLE PASS lifecycle=1 deterministic=1 capacity=1 sorting=1 batching=1 reset=1\n";return 0;}
