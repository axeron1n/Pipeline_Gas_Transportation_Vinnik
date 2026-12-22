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

double Pipe::getPathWeight() const
{
    return underRepair ? numeric_limits<double>::infinity() : lengthKm;
}

optional<int64_t> Pipe::getCapacity() const
{
    if (underRepair)
        return 0;
    
    constexpr long double scale = 1'000'000.0L;
    const long double diameterM = diameterMm / 1000.0L;
    const long double lengthRoot = sqrt(static_cast<long double>(lengthKm)) * sqrt(1000.0L);
    // d² × √d / √L = √(d⁵/L). Диаметр и длина приведены к метрам.
    const long double capacity = round(scale * diameterM * diameterM * sqrt(diameterM) / lengthRoot);
    const long double limit = ldexp(1.0L, numeric_limits<int64_t>::digits);
    if (!isfinite(capacity) || capacity >= limit)
        return nullopt;
    return static_cast<int64_t>(capacity);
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
