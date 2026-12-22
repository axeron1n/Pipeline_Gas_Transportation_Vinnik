#include "GasNetwork.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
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

optional<int64_t> GasNetwork::maxFlow(int sourceId, int sinkId) const
{
    if (!stations.contains(sourceId) || !stations.contains(sinkId))
        return nullopt;
    if (sourceId == sinkId)
        return 0;
    struct ResidualEdge {
        int from;
        int to;
        int64_t capacity;
    };
    vector<ResidualEdge> edges;
    unordered_map<int, vector<size_t>> outgoing;
    for (const auto& [pipeId, connection] : connections) {
        const auto capacity = pipes.at(pipeId).getCapacity();
        if (!capacity)
            return nullopt;
        if (*capacity == 0)
            continue;
        const auto [from, to] = connection;
        outgoing[from].push_back(edges.size());
        edges.push_back({from, to, *capacity});
        outgoing[to].push_back(edges.size());
        edges.push_back({to, from, 0});
    }

    // Эдмондс — Карп. Поиск в ширину находит кратчайший увеличивающий путь по числу рёбер.
    int64_t total = 0;
    while (true) {
        unordered_map<int, size_t> previousEdge{{sourceId, edges.size()}};
        queue<int> pending;
        pending.push(sourceId);
        while (!pending.empty() && !previousEdge.contains(sinkId)) {
            const int station = pending.front();
            pending.pop();
            const auto links = outgoing.find(station);
            if (links == outgoing.end())
                continue;
            for (size_t edgeId : links->second) {
                const auto& edge = edges[edgeId];
                if (edge.capacity > 0 && previousEdge.emplace(edge.to, edgeId).second)
                    pending.push(edge.to);
            }
        }
        if (!previousEdge.contains(sinkId))
            return total;
        int64_t added = numeric_limits<int64_t>::max();
        for (int station = sinkId; station != sourceId;) {
            const auto& edge = edges[previousEdge.at(station)];
            added = min(added, edge.capacity);
            station = edge.from;
        }
        if (added > numeric_limits<int64_t>::max() - total)
            return nullopt;
        total += added;

        for (int station = sinkId; station != sourceId;) {
            const size_t edgeId = previousEdge.at(station);
            auto& edge = edges[edgeId];
            edge.capacity -= added;
            // Прямое и обратное рёбра хранятся соседней парой
            edges[edgeId ^ 1].capacity += added;
            station = edge.from;
        }
    }
}

optional<ShortestPath> GasNetwork::shortestPath(int sourceId, int destinationId) const
{
    if (!stations.contains(sourceId) || !stations.contains(destinationId))
        return nullopt;

    struct RouteEdge {
        int to;
        int pipeId;
        double weight;
    };
    unordered_map<int, vector<RouteEdge>> outgoing;
    for (const auto& [pipeId, connection] : connections) {
        const double weight = pipes.at(pipeId).getPathWeight();
        if (isfinite(weight))
            outgoing [connection.fromStationId].push_back({connection.toStationId, pipeId, weight});
    }

    // Дейкстра. Запоминаем КС и трубу, через которые обновили расстояние.
    unordered_map<int, long double> distances{{sourceId, 0}};
    unordered_map<int, pair<int, int>> previous;
    using QueueItem = pair<long double, int>;
    priority_queue<QueueItem, vector<QueueItem>, greater<QueueItem>> pending;
    pending.emplace(0, sourceId);
    while (!pending.empty()) {
        const auto [distance, station] = pending.top();
        pending.pop();
        if (distance != distances.at(station))
            continue;
        if (station == destinationId)
            break;
        const auto links = outgoing.find(station);
        if (links == outgoing.end())
            continue;
        for (const auto& [to, pipeId, weight] : links->second) {
            const long double candidate = distance + weight;
            const auto known = distances.find(to);
            if (known == distances.end() || candidate < known->second) {
                distances.insert_or_assign(to, candidate);
                previous.insert_or_assign(to, pair{station, pipeId});
                pending.emplace(candidate, to);
            }
        }
    }

    const auto distance = distances.find(destinationId);
    if (distance == distances.end())
        return nullopt;

    ShortestPath result;
    result.lengthKm = distance->second;
    int station = destinationId;
    result.stationIds.push_back(station);
    while (station != sourceId) {
        const auto [from, pipeId] = previous.at(station);
        result.pipeIds.push_back(pipeId);
        result.stationIds.push_back(from);
        station = from;
    }
    reverse(result.stationIds.begin(), result.stationIds.end());
    reverse(result.pipeIds.begin(), result.pipeIds.end());
    return result;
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
