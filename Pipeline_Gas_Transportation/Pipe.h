#pragma once
#include <cstdint>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>

class Pipe {
public:
    bool readFromConsole(int presetDiameter = 0);

    static int readDiameter();
    static bool isSupportedDiameter(double diameter);

    int getId() const;
    const std::string& getName() const;
    double getDiameter() const;
    double getPathWeight() const;
    std::optional<std::int64_t> getCapacity() const;

    bool isUnderRepair() const;
    void setUnderRepair(bool value);

    void save(std::ofstream& out) const;
    bool load(std::ifstream& in);

    friend std::ostream& operator<<(std::ostream& out, const Pipe& pipe);

private:
    friend class GasNetwork;
    static int maxId;

    int id = 0;
    std::string markName;
    double lengthKm = 0;
    double diameterMm = 0;
    bool underRepair = false;
};
