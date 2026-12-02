// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/spatial.h"
#include <iostream>
int main(){std::string error;if(!retrogiva::spatial::validate(error)){std::cerr<<error<<'\n';return 1;}std::cout<<"SPATIAL PASS pan=1 attenuation=1 pcm=1 lifecycle=1 capacity=1 reset=1\n";return 0;}
