#include "GasNetwork.h"
#include "utils.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

using namespace std;

const Pipe& GasNetwork::addPipe(Pipe pipe)
{
    int id = pipe.getId();
    return pipes.emplace(id, move(pipe)).first->second;
}

const CompressorStation& GasNetwork::addStation(CompressorStation station)
{
    int id = station.getId();
    return stations.emplace(id, move(station)).first->second;
}

Pipe& GasNetwork::getPipe(int id)
{
    return pipes.at(id);
}

CompressorStation& GasNetwork::getStation(int id)
{
    return stations.at(id);
}

bool GasNetwork::removePipe(int id)
{
    disconnectPipe(id);
    return pipes.erase(id) > 0;
}

bool GasNetwork::removeStation(int id)
{
    if (stations.erase(id) == 0)
        return false;
    erase_if(connections, [id](const auto& entry) {
        const auto& connection = entry.second;
        return connection.fromStationId == id || connection.toStationId == id;
    });
    return true;
}

int GasNetwork::findFreePipe(int diameter) const
{
    int selectedId = 0;
    for (const auto& [id, pipe] : pipes) {
        if (pipe.getDiameter() == diameter && !connections.contains(id) && (selectedId == 0 || id < selectedId))
        selectedId = id;
    }
    return selectedId;
}

bool GasNetwork::connectPipe(int pipeId, int fromStationId, int toStationId)
{
    const auto pipe = pipes.find(pipeId);
    if (pipe == pipes.end() || !Pipe::isSupportedDiameter(pipe->second.getDiameter())
        || fromStationId == toStationId || !stations.contains(fromStationId) || !stations.contains(toStationId))
        return false;
    return connections.emplace(pipeId, PipeConnection{fromStationId, toStationId}).second;
}

bool GasNetwork::disconnectPipe(int pipeId)
{
    return connections.erase(pipeId) > 0;
}

const map<int, PipeConnection>& GasNetwork::getConnections() const
{
    return connections;
}

optional<vector<int>> GasNetwork::topologicalSort() const
{
    unordered_map<int, size_t> inDegree;
    unordered_map<int, vector<int>> outgoing;
    for (const auto& [id, station] : stations)
        inDegree.emplace(id, 0);
    for (const auto& [pipeId, connection] : connections) {
        outgoing[connection.fromStationId].push_back(connection.toStationId);
        ++inDegree.at(connection.toStationId);
    }

    // Алгоритм Кана: из доступных КС первой выбираем КС с меньшим id
    priority_queue<int, vector<int>, greater<int>> ready;
    for (const auto& [id, degree] : inDegree)
        if (degree == 0)
            ready.push(id);
    vector<int> order;
    order.reserve(stations.size());
    while (!ready.empty()) {
        const int id = ready.top();
        ready.pop();
        order.push_back(id);
        const auto next = outgoing.find(id);
        if (next != outgoing.end())
            for (int toId : next->second)
                if (--inDegree.at(toId) == 0)
                    ready.push(toId);
    }

    if (order.size() != stations.size())
        return nullopt;
    return order;
}

void GasNetwork::setPipesUnderRepair(const set<int>& ids, bool underRepair)
{
    for (int id : ids)
        pipes.at(id).setUnderRepair(underRepair);
}

void GasNetwork::removePipes(const set<int>& ids)
{
    for (int id : ids)
        removePipe(id);
}

const unordered_map<int, Pipe>& GasNetwork::getPipes() const
{
    return pipes;
}

const unordered_map<int, CompressorStation>& GasNetwork::getStations() const
{
    return stations;
}

set<int> GasNetwork::findPipesByName(const string& part) const
{
    return findIds(pipes, [&part](const Pipe& pipe) {
        return pipe.getName().find(part) != string::npos;
    });
}

set<int> GasNetwork::findPipesByRepair(bool underRepair) const
{
    return findIds(pipes, [underRepair](const Pipe& pipe) {
        return pipe.isUnderRepair() == underRepair;
    });
}

set<int> GasNetwork::findStationsByName(const string& part) const
{
    return findIds(stations, [&part](const CompressorStation& station) {
        return station.getName().find(part) != string::npos;
    });
}

set<int> GasNetwork::findStationsByUnusedPercent(double minPercent, double maxPercent) const
{
    return findIds(stations, [minPercent, maxPercent](const CompressorStation& station) {
        double percent = station.getUnusedPercent();
        return percent >= minPercent && percent <= maxPercent;
    });
}

bool GasNetwork::save(const string& filename) const
{
    ofstream out(filename);
    if (!out)
        return false;
    out.precision(numeric_limits<double>::max_digits10);
    savePipes(out);
    saveStations(out);
    saveConnections(out);
    out.close();
    return !out.fail();
}

template <typename T>
static bool loadObjects(ifstream& in, unordered_map<int, T>& result, int& maxId)
{
    int count = 0;
    if (!readValuesLine(in, count) || count < 0)
        return false;
    for (int i = 0; i < count; ++i) {
        T object;
        if (!object.load(in))
            return false;
        const int id = object.getId();
        if (!result.emplace(id, move(object)).second)
            return false;
        maxId = max(maxId, id);
    }
    return true;
}

bool GasNetwork::load(const string& filename)
{
    ifstream in(filename);
    if (!in)
        return false;
    GasNetwork loaded;
    int maxPipeId = Pipe::maxId;
    int maxStationId = CompressorStation::maxId;
    if (!loadObjects(in, loaded.pipes, maxPipeId) || !loadObjects(in, loaded.stations, maxStationId)
        || !loaded.loadConnections(in))
        return false;
    pipes.swap(loaded.pipes);
    stations.swap(loaded.stations);
    connections.swap(loaded.connections);
    Pipe::maxId = maxPipeId;
    CompressorStation::maxId = maxStationId;
    return true;
}

void GasNetwork::savePipes(ofstream& out) const
{
    out << pipes.size() << "\n";
    for (const auto& [id, pipe] : pipes)
        pipe.save(out);
}

void GasNetwork::saveStations(ofstream& out) const
{
    out << stations.size() << "\n";
    for (const auto& [id, station] : stations)
        station.save(out);
}

void GasNetwork::saveConnections(ofstream& out) const
{
    out << "CONNECTIONS " << connections.size() << "\n";
    for (const auto& [pipeId, connection] : connections)
        out << pipeId << " " << connection.fromStationId << " " << connection.toStationId << "\n";
}

bool GasNetwork::loadConnections(ifstream& in)
{
    in >> ws;
    if (in.bad())
        return false;
    if (in.eof())
        return true;
    string section;
    int count = 0;
    if (!readValuesLine(in, section, count) || section != "CONNECTIONS"
        || count < 0 || static_cast<size_t>(count) > pipes.size())
        return false;
    for (int i = 0; i < count; ++i) {
        int pipeId = 0, fromId = 0, toId = 0;
        if (!readValuesLine(in, pipeId, fromId, toId) || !connectPipe(pipeId, fromId, toId))
            return false;
    }

    in >> ws;
    return !in.bad() && in.eof();
}
