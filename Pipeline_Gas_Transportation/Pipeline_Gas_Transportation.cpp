#include "GasNetwork.h"
#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <fstream>
#include "utils.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <set>
#include <utility>
#ifdef _WIN32   // поддержка русского языка
#define NOMINMAX
#include <Windows.h>
#endif

using namespace std;

int readMenuChoice(const string& menu, int maxChoice)
{
    cout << menu;
    return readNumber("Выберите пункт: ", 0, maxChoice);
}

// Просит id существующего объекта, пока не введут верный; 0 - отмена
template <typename Map>
int readExistingId(const Map& objects, const string& prompt)
{
    if (objects.empty()) {
        cout << "Список пуст.\n";
        return 0;
    }
    while (true) {
        int id = readNumber(prompt + " (0 - отмена): ", 0, numeric_limits<int>::max());
        if (id == 0 || objects.count(id) > 0)
            return id;
        cout << "Объект с id " << id << " не найден.\n";
    }
}

template <typename T>
void showFound(const unordered_map<int, T>& objects, const set<int>& ids, const string& kind)
{
    cout << "Найдено " << kind << ": " << ids.size() << "\n";
    printObjects(objects, ids);
}

int addPipe(GasNetwork& network, int diameter = 0)
{
    Pipe pipe;
    if (!pipe.readFromConsole(diameter)) {
        cout << " Не удалось добавить трубу.\n";
        return 0;
    }
    const Pipe& added = network.addPipe(move(pipe));
    cout << "Добавлено: " << added << "\n";
    return added.getId();
}

void addStation(GasNetwork& network)
{
    CompressorStation station;
    if (!station.readFromConsole()) {
        cout << "Не удалось добавить КС: достигнут предел ID.\n";
        return;
    }
    const CompressorStation& added = network.addStation(move(station));
    cout << "Добавлено: " << added << "\n";
}

void showAll(const GasNetwork& network)
{
    const auto& pipes = network.getPipes();
    const auto& stations = network.getStations();
    cout << "Трубы (" << pipes.size() << "):\n";
    printObjects(pipes);
    cout << "КС (" << stations.size() << "):\n";
    printObjects(stations);
}

void editPipe(GasNetwork& network)
{
    int id = readExistingId(network.getPipes(), "id трубы");
    if (id == 0)
        return;
    Pipe& pipe = network.getPipe(id);
    pipe.setUnderRepair(readYesNo("Труба в ремонте? (1-да/0-нет): "));
    cout << "Изменено: " << pipe << "\n";
}

int readShopChangeCount(int available, bool start)
{
    if (available == 0) {
        cout << (start ? "Все цехи уже в работе.\n" : "Нет работающих цехов.\n");
        return 0;
    }
    string prompt = start ? "Количество цехов для запуска" : "Количество цехов для остановки";
    return readNumber(prompt + " (1.." + to_string(available) + "): ", 1, available);
}

void changeStationShops(CompressorStation& station, bool start, int count)
{
    bool changed = start ? station.startShops(count) : station.stopShops(count);
    if (changed)
        cout << (start ? "Запущено цехов: " : "Остановлено цехов: ") << count << ". " << station << "\n";
    else
        cout << station << ". " << (start ? "Недостаточно свободных цехов." : "Недостаточно работающих цехов.") << "\n";
}

void editStationShops(CompressorStation& station)
{
    int choice = readMenuChoice("1. Запустить цехи\n2. Остановить цехи\n0. Назад\n", 2);
    if (choice == 0)
        return;
    bool start = choice == 1;
    int available = start ? station.getFreeShops() : station.getWorkingShops();
    int count = readShopChangeCount(available, start);
    if (count > 0)
        changeStationShops(station, start, count);
}

void editStation(GasNetwork& network)
{
    int id = readExistingId(network.getStations(), "id КС");
    if (id != 0)
        editStationShops(network.getStation(id));
}

void deletePipe(GasNetwork& network)
{
    int id = readExistingId(network.getPipes(), "id трубы для удаления");
    if (id != 0 && network.removePipe(id))
        cout << "Труба id=" << id << " удалена.\n";
}

void deleteStation(GasNetwork& network)
{
    int id = readExistingId(network.getStations(), "id КС для удаления");
    if (id != 0 && network.removeStation(id))
        cout << "КС id=" << id << " удалена.\n";
}

bool chooseFoundIds(set<int>& ids)
{
    int choice = readMenuChoice("1. Все найденные\n2. Выбрать по id\n0. Отмена\n", 2);
    if (choice == 2)
        ids = readIdsFrom(ids);
    return choice != 0 && !ids.empty();
}

void setRepairBatch(GasNetwork& network, const set<int>& ids)
{
    network.setPipesUnderRepair(ids, readYesNo("Труба в ремонте? (1-да/0-нет): "));
    cout << "Изменено труб: " << ids.size() << "\n";
}

bool confirmBatchDeletion(const string& kind, size_t count)
{
    if (readYesNo("К удалению выбрано " + kind + ": " + to_string(count) + ". Удалить? (1-да/0-нет): "))
        return true;
    cout << "Удаление отменено.\n";
    return false;
}

void deletePipesBatch(GasNetwork& network, const set<int>& ids)
{
    if (!confirmBatchDeletion("труб", ids.size()))
        return;
    network.removePipes(ids);
    cout << "Удалено труб: " << ids.size() << "\n";
}

void editPipesBatch(GasNetwork& network, set<int>& ids)
{
    int action = readMenuChoice("Пакетное редактирование найденных труб:\n"
                                "1. Изменить признак «в ремонте»\n2. Удалить\n0. Назад\n", 2);
    if (action == 0 || !chooseFoundIds(ids))
        return;
    if (action == 1)
        setRepairBatch(network, ids);
    else
        deletePipesBatch(network, ids);
}

void searchPipes(GasNetwork& network)
{
    int choice = readMenuChoice("Поиск труб:\n1. По названию\n2. По признаку «в ремонте»\n0. Назад\n", 2);
    if (choice == 0)
        return;
    set<int> ids = (choice == 1)
        ? network.findPipesByName(readNonEmptyLine("Часть названия: "))
        : network.findPipesByRepair(readYesNo("Искать трубы в ремонте? (1-да/0-нет): "));
    showFound(network.getPipes(), ids, "труб");
    if (!ids.empty())
        editPipesBatch(network, ids);
}

void deleteStationsBatch(GasNetwork& network, const set<int>& ids)
{
    if (!confirmBatchDeletion("КС", ids.size()))
        return;

    for (int id : ids)
        network.removeStation(id);
    cout << "Удалено КС: " << ids.size() << "\n";
}

void changeStationsShopsBatch(GasNetwork& network, const set<int>& ids, bool start)
{
    int available = 0;
    for (int id : ids) {
        const auto& station = network.getStation(id);
        available = max(available, start ? station.getFreeShops() : station.getWorkingShops());
    }

    int count = readShopChangeCount(available, start);
    if (count == 0)
        return;

    for (int id : ids)
        changeStationShops(network.getStation(id), start, count);
}

void editStationsBatch(GasNetwork& network, set<int>& ids)
{
    int action = readMenuChoice("Пакетное редактирование найденных КС:\n"
                            "1. Запустить цехи на выбранных КС\n"
                            "2. Остановить цехи на выбранных КС\n"
                            "3. Удалить\n0. Назад\n", 3);
    if (action == 0 || !chooseFoundIds(ids))
        return;
    if (action == 3) {
        deleteStationsBatch(network, ids);
        return;
    }
    changeStationsShopsBatch(network, ids, action == 1);
}

set<int> findStationsByPercentRange(const GasNetwork& network)
{
    double minPercent = readNumber("Процент незадействованных цехов от (0..100): ", 0.0, 100.0);
    double maxPercent = readNumber("до (не меньше нижней границы, не больше 100): ", minPercent, 100.0);
    return network.findStationsByUnusedPercent(minPercent, maxPercent);
}

void searchStations(GasNetwork& network)
{
    int choice = readMenuChoice("Поиск КС:\n1. По названию\n2. По проценту незадействованных цехов\n0. Назад\n", 2);
    if (choice == 0)
        return;
    set<int> ids = (choice == 1)
        ? network.findStationsByName(readNonEmptyLine("Часть названия: "))
        : findStationsByPercentRange(network);
    showFound(network.getStations(), ids, "КС");
    if (!ids.empty())
        editStationsBatch(network, ids);
}

void saveData(const GasNetwork& network)
{
    string fileName = readNonEmptyLine("Имя файла для сохранения: ");
    if (network.save(fileName))
        cout << "Данные сохранены в файл «" << fileName << "».\n";
    else
        cout << "Не удалось сохранить данные в файл «" << fileName << "».\n";
}

void loadData(GasNetwork& network)
{
    string fileName = readNonEmptyLine("Имя файла для загрузки: ");
    if (network.load(fileName))
        cout << "Данные загружены из файла «" << fileName << "».\n";
    else
        cout << "Не удалось загрузить данные из файла «" << fileName << "».\n";
}

void connectStations(GasNetwork& network)
{
    const auto& stations = network.getStations();
    if (stations.size() < 2) {
        cout << "Для соединения нужны как минимум две КС.\n";
        return;
    }
    printObjects(stations);
    const int fromId = readExistingId(stations, "id КС входа");
    if (fromId == 0)
        return;
    const int toId = readExistingId(stations, "id КС выхода");
    if (toId == 0)
        return;
    if (fromId == toId) {
        cout << "КС входа и выхода должны быть разными.\n";
        return;
    }

    const int diameter = Pipe::readDiameter();
    int pipeId = network.findFreePipe(diameter);
    if (pipeId == 0) {
        cout << "Свободной трубы диаметром " << diameter << " мм нет. Создаём трубу.\n";
        pipeId = addPipe(network, diameter);
        if (pipeId == 0)
            return;
    }
    if (network.connectPipe(pipeId, fromId, toId))
        cout << "Соединено: КС " << fromId << " -> КС " << toId << " (труба id=" << pipeId << ").\n";
    else
        cout << "Не удалось соединить КС.\n";
}

void showConnections(const GasNetwork& network)
{
    const auto& connections = network.getConnections();
    if (connections.empty()) {
        cout << "В сети нет соединений.\n";
        return;
    }
    cout << "Соединения (" << connections.size() << "):\n";
    for (const auto& [pipeId, connection] : connections) {
        const auto& pipe = network.getPipes().at(pipeId);
        cout << "КС " << connection.fromStationId << " -> КС " << connection.toStationId
            << " (труба id=" << pipeId << ", " << pipe.getDiameter() << " мм).\n";
    }
}

void disconnectStations(GasNetwork& network)
{
    const auto& connections = network.getConnections();
    showConnections(network);
    if (connections.empty())
        return;
    const int pipeId = readExistingId(connections, "id трубы для отсоединения");
    if (pipeId != 0 && network.disconnectPipe(pipeId))
        cout << "Соединение удалено. Труба id=" << pipeId << " свободна.\n";
}

void showTopologicalOrder(const GasNetwork& network)
{
    const auto order = network.topologicalSort();
    if (!order) {
        cout << "В сети есть цикл. Топологическая сортировка невозможна.\n";
        return;
    }
    if (order->empty()) {
        cout << "В сети нет КС.\n";
        return;
    }
    cout << "Топологический порядок КС (id):";
    for (int id : *order)
        cout << " " << id;
    cout << "\n";
}

optional<pair<int, int>> readRouteEndpoints(const GasNetwork& network)
{
    const auto& stations = network.getStations();
    if (stations.empty()) {
        cout << "В сети нет КС.\n";
        return nullopt;
    }
    printObjects(stations);
    const int sourceId = readExistingId(stations, "id начальной КС");
    if (sourceId == 0)
        return nullopt;
    const int destinationId = readExistingId(stations, "id конечной КС");
    if (destinationId == 0)
        return nullopt;
    return pair{sourceId, destinationId};
}

void showMaxFlow(const GasNetwork& network)
{
    const auto endpoints = readRouteEndpoints(network);
    if (!endpoints)
        return;
    const auto [source, sink] = *endpoints;
    if (source == sink) {
        cout << "Начальная и конечная КС должны быть разными.\n";
        return;
    }
    const auto flow = network.maxFlow(source, sink);
    if (!flow) {
        cout << "Пропускная способность превышает диапазон расчета.\n";
        return;
    }
    cout << "Максимальный поток: " << *flow << " усл. ед.\n";
}

void showShortestPath(const GasNetwork& network)
{
    const auto endpoints = readRouteEndpoints(network);
    if (!endpoints)
        return;
    const auto [source, destination] = *endpoints;
    const auto path = network.shortestPath(source, destination);
    if (!path) {
        cout << "Маршрут между выбранными КС отсутствует.\n";
        return;
    }
    if (!isfinite(path->lengthKm)) {
        cout << "Длина маршрута превышает диапазон расчета.\n";
        return;
    }

    cout << "Кратчайший путь: КС " << path->stationIds.front();
    for (size_t i = 0; i < path->pipeIds.size(); ++i)
        cout << " --(труба id=" << path->pipeIds[i] << ")-> КС " << path->stationIds[i+1];
    cout << "\nДлина пути: " << std::format("{:.12g}", path->lengthKm) << " км.\n";
}

void printMenu()
{
    cout << "\n1. Добавить трубу\n2. Добавить КС\n3. Просмотр всех объектов\n"
        << "4. Редактировать трубу\n5. Редактировать КС\n6. Удалить трубу\n"
        << "7. Удалить КС\n8. Поиск и пакетное редактирование труб\n"
        << "9. Поиск и пакетное редактирование КС\n10. Сохранить\n"
        << "11. Загрузить\n12. Соединить КС трубой\n13. Показать соединения\n"
        << "14. Отсоединить трубу\n15. Топологическая сортировка\n"
        << "16. Максимальный поток между КС\n17. Кратчайший путь между КС\n0. Выход\n";
}

int main()
{
#ifdef _WIN32   // поддержка русского языка
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const auto now = chrono::system_clock::now();
    const auto seconds = chrono::floor<chrono::seconds>(now);
    const auto micros = chrono::duration_cast<chrono::microseconds>(now - seconds).count();
    const std::time_t timestamp = chrono::system_clock::to_time_t(seconds);

    std::tm local{};
    char date[32]{};
#ifdef _WIN32
    const bool localOk = ::localtime_s(&local, &timestamp) == 0;
#else
    const bool localOk = ::localtime_r(&timestamp, &local) != nullptr;
#endif

    const string time = localOk && std::strftime(date, sizeof(date), "%d_%m_%Y %H_%M_%S", &local)
        ? std::format("{}.{:06}", date, micros)
        : std::format("timestamp_{}", now.time_since_epoch().count());
    
    ofstream logfile("log_" + time + ".txt");
    redirect_output_wrapper cerr_out(cerr);
    if (logfile)
        cerr_out.redirect(logfile);
    cerr.precision(numeric_limits<double>::max_digits10);

    GasNetwork network;

    while (true) {
        printMenu();
        switch (readNumber("Выберите действие: ", 0, 17)) {
        case 1:
            addPipe(network);
            break;
        case 2:
            addStation(network);
            break;
        case 3:
            showAll(network);
            break;
        case 4:
            editPipe(network);
            break;
        case 5:
            editStation(network);
            break;
        case 6:
            deletePipe(network);
            break;
        case 7:
            deleteStation(network);
            break;
        case 8:
            searchPipes(network);
            break;
        case 9:
            searchStations(network);
            break;
        case 10:
            saveData(network);
            break;
        case 11:
            loadData(network);
            break;
        case 12:
            connectStations(network);
            break;
        case 13:
            showConnections(network);
            break;
        case 14:
            disconnectStations(network);
            break;
        case 15:
            showTopologicalOrder(network);
            break;
        case 16:
            showMaxFlow(network);
            break;
        case 17:
            showShortestPath(network);
            break;
        case 0:
            return 0;
        }
    }
}
