#include "Pipe.h"
#include "utils.h"
#include <cmath>
#include <limits>

using namespace std;

int Pipe::maxId = 0;

bool Pipe::readFromConsole(int presetDiameter)
{
    if (maxId == numeric_limits<int>::max() || (presetDiameter != 0 && !isSupportedDiameter(presetDiameter)))
        return false;
    markName = readNonEmptyLine("Километровая отметка (название) трубы: ");
    lengthKm = readPositiveDouble("Длина трубы, км: ");
    diameterMm = presetDiameter == 0 ? readDiameter() : presetDiameter;
    underRepair = readYesNo("Труба в ремонте? (1-да/0-нет): ");
    id = ++maxId;
    return true;
}

int Pipe::readDiameter()
{
    while (true) {
        int diameter = readNumber("Диаметр трубы (500, 700, 1000 или 1400 мм): ", 500, 1400, false);
        if (isSupportedDiameter(diameter)) {
            cerr << diameter << '\n';
            return diameter;
        }
        cout << "Выберите один из указанных диаметров.\n";
    }
}

bool Pipe::isSupportedDiameter(double diameter)
{
    return diameter == 500 || diameter == 700 || diameter == 1000 || diameter == 1400;
}

int Pipe::getId() const
{
    return id;
}

const string& Pipe::getName() const
{
    return markName;
}

double Pipe::getDiameter() const
{
    return diameterMm;
}

bool Pipe::isUnderRepair() const
{
    return underRepair;
}

void Pipe::setUnderRepair(bool value)
{
    underRepair = value;
}

void Pipe::save(ofstream& out) const
{
    out << id << "\n" << markName << "\n"
        << lengthKm << " " << diameterMm << " " << underRepair << "\n";
}

bool Pipe::load(ifstream& in)
{
    return readObjectHeader(in, id, markName)
        && readValuesLine(in, lengthKm, diameterMm, underRepair)
        && isfinite(lengthKm) && lengthKm > 0
        && isfinite(diameterMm) && diameterMm > 0;
}

ostream& operator<<(ostream& out, const Pipe& pipe)
{
    out << "Труба id=" << pipe.id << " «" << pipe.markName << "»: длина " << pipe.lengthKm << "км, диаметр "
        << pipe.diameterMm << "мм, в ремонте: " << (pipe.underRepair ? "да" : "нет");
    return out;
}
