#pragma once
#include "CompressorStation.h"
#include "Pipe.h"
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

struct PipeConnection {
    int fromStationId;
    int toStationId;
};

struct ShortestPath {
    long double lengthKm = 0;
    std::vector<int> stationIds;
    std::vector<int> pipeIds;
};

class GasNetwork {
public:
    const Pipe& addPipe(Pipe pipe);
    const CompressorStation& addStation(CompressorStation station);

    Pipe& getPipe(int id);
    CompressorStation& getStation(int id);

    bool removePipe(int id);
    bool removeStation(int id);

    int findFreePipe(int diameter) const;
    bool connectPipe(int pipeId, int fromStationId, int toStationId);
    bool disconnectPipe(int pipeId);
    const std::map<int, PipeConnection>& getConnections() const;
    std::optional<std::vector<int>> topologicalSort() const;
    std::optional<std::int64_t> maxFlow(int sourceId, int sinkId) const;
    std::optional<ShortestPath> shortestPath(int sourceId, int destinationId) const;

    void setPipesUnderRepair(const std::set<int>& ids, bool underRepair);
    void removePipes(const std::set<int>& ids);

    const std::unordered_map<int, Pipe>& getPipes() const;
    const std::unordered_map<int, CompressorStation>& getStations() const;

    std::set<int> findPipesByName(const std::string& part) const;
    std::set<int> findPipesByRepair(bool underRepair) const;
    std::set<int> findStationsByName(const std::string& part) const;
    std::set<int> findStationsByUnusedPercent(double minPercent, double maxPercent) const;

    bool save(const std::string& fileName) const;
    bool load(const std::string& fileName);
private:
    std::unordered_map<int, Pipe> pipes;
    std::unordered_map<int, CompressorStation> stations;
    std::map<int, PipeConnection> connections;

    void savePipes(std::ofstream& out) const;
    void saveStations(std::ofstream& out) const;
    void saveConnections(std::ofstream& out) const;
    bool loadConnections(std::ifstream& in);
};
