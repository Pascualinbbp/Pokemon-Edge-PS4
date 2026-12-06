#pragma once
#include <string>

// Clima (tabla weather) y la fusión de dos climas en uno nuevo (tabla weather_fusion).
struct Weather {
    int id = -1;
    std::string name;
    std::string description;
    int typeId = -1; // tipo que adopta un pokémon de habilidad 'por clima' (Castform) con este clima
};

struct WeatherFusion {
    int a = -1;
    int b = -1;
    int result = -1;
};
