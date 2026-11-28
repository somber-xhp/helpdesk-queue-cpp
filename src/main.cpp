#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

struct Ticket {
    int id = 0;
    std::string name, category;
    int minutes = 0, arrival = 0;
};

class TicketQueue {
    std::vector<Ticket> slots = std::vector<Ticket>(4);
    std::size_t front = 0, count = 0;
    Ticket& at(std::size_t i) { return slots[(front + i) % slots.size()]; }
    void grow() {
        if (count < slots.size()) return;
        std::vector<Ticket> bigger(slots.size() * 2);
        for (std::size_t i = 0; i < count; ++i) bigger[i] = std::move(at(i));
        slots.swap(bigger);
        front = 0;
    }
public:
    std::size_t size() const { return count; }
    const Ticket& operator[](std::size_t i) const {
        return slots[(front + i) % slots.size()];
    }
    void insert(std::size_t pos, Ticket ticket) {
        if (pos > count) throw std::out_of_range("Queue position");
        grow();
        if (pos == 0 && count != 0) {
            front = (front + slots.size() - 1) % slots.size();
        } else {
            for (auto i = count; i > pos; --i) at(i) = std::move(at(i-1));
        }
        at(pos) = std::move(ticket);
        ++count;
    }
    Ticket remove(std::size_t pos) {
        if (pos >= count) throw std::out_of_range("Queue position");
        Ticket ticket = std::move(at(pos));
        if (pos == 0) {
            at(0) = {};
            front = (front + 1) % slots.size();
        } else {
            for (auto i = pos; i + 1 < count; ++i) at(i) = std::move(at(i+1));
            at(count-1) = {};
        }
        --count;
        return ticket;
    }
};

enum class Kind { Add, Serve, Cancel };
struct Action { Kind kind; Ticket ticket; std::size_t position; };

class ActionStack {
    std::vector<Action> actions;
public:
    bool empty() const { return actions.empty(); }
    void push(Action action) { actions.push_back(std::move(action)); }
    Action pop() {
        if (empty()) throw std::logic_error("Empty undo history");
        auto last = std::move(actions.back());
        actions.pop_back();
        return last;
    }
};

std::string csvField(const std::string& value) {
    std::string out = "\"";
    for (char c : value) {
        if (c == '"') out += '"';
        out += c;
    }
    return out + '"';
}

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t i = 0;
    while (true) {
        std::string field;
        if (i < line.size() && line[i] == '"') {
            ++i;
            bool closed = false;
            while (i < line.size()) {
                char c = line[i++];
                if (c != '"') field += c;
                else if (i < line.size() && line[i] == '"') { field += '"'; ++i; }
                else { closed = true; break; }
            }
            if (!closed) throw std::runtime_error("Unclosed CSV quote");
        } else {
            while (i < line.size() && line[i] != ',') {
                if (line[i] == '"') throw std::runtime_error("Unexpected CSV quote");
                field += line[i++];
            }
        }
        fields.push_back(std::move(field));
        if (i == line.size()) return fields;
        if (line[i++] != ',') throw std::runtime_error("Expected CSV comma");
    }
}

int number(const std::string& value, int min) {
    std::size_t used = 0;
    int n = std::stoi(value, &used);
    if (used != value.size() || n < min) throw std::runtime_error("Invalid number: " + value);
    return n;
}

constexpr auto header = "id,student_name,category,minutes,arrival_minute";
struct Snapshot { std::vector<Ticket> tickets; long long nextId = 1; };
Snapshot readCsv(const std::string& path) {
    std::ifstream input(path);
    std::string line;
    auto readLine = [&] {
        if (!std::getline(input, line)) return false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return true;
    };
    if (!readLine() || line != header) throw std::runtime_error("Cannot read CSV header: " + path);
    Snapshot result;
    std::unordered_set<int> ids;
    while (readLine()) {
        if (line.empty()) continue;
        auto f = splitCsv(line);
        if (f.size() != 5 || f[1].empty() || f[2].empty())
            throw std::runtime_error("Invalid CSV ticket");
        Ticket t{number(f[0],1), f[1], f[2], number(f[3],1), number(f[4],0)};
        if (!ids.insert(t.id).second) throw std::runtime_error("Duplicate ticket ID");
        result.nextId = std::max(result.nextId, 1LL + t.id);
        result.tickets.push_back(std::move(t));
    }
    if (!input.eof()) throw std::runtime_error("CSV read failed");
    return result;
}

class HelpDesk {
    TicketQueue queue;
    ActionStack history;
    std::vector<Ticket> served;
    long long nextId = 1;
public:
    void add(const std::string& name, const std::string& category, int minutes) {
        if (name.empty() || category.empty()) throw std::runtime_error("Name and category required");
        if (nextId > std::numeric_limits<int>::max()) throw std::runtime_error("Ticket IDs exhausted");
        Ticket t{static_cast<int>(nextId++),name,category,minutes,0};
        queue.insert(queue.size(),t);
        history.push({Kind::Add,t,queue.size()-1});
        std::cout << "Added #" << t.id << '\n';
    }
    void serve() {
        if (queue.size() == 0) { std::cout << "Queue is empty\n"; return; }
        Ticket t = queue.remove(0);
        served.push_back(t);
        history.push({Kind::Serve,t,0});
        std::cout << "Served #" << t.id << '\n';
    }
    void cancel(int id) {
        for (std::size_t i = 0; i < queue.size(); ++i) {
            if (queue[i].id == id) {
                history.push({Kind::Cancel,queue.remove(i),i});
                std::cout << "Cancelled #" << id << '\n';
                return;
            }
        }
        std::cout << "Ticket not found\n";
    }
    void undo() {
        if (history.empty()) { std::cout << "Nothing to undo\n"; return; }
        Action a = history.pop();
        if (a.kind == Kind::Add) queue.remove(queue.size()-1);
        else {
            queue.insert(a.position,a.ticket);
            if (a.kind == Kind::Serve) served.pop_back();
        }
        std::cout << "Undid action on #" << a.ticket.id << '\n';
    }
    void print() const {
        long long total = 0;
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const Ticket& t = queue[i];
            std::cout << '#' << t.id << " | " << t.name << " | " << t.category
                      << " | " << t.minutes << " min\n";
            total += t.minutes;
        }
        std::cout << "Total waiting minutes: " << total << '\n';
    }
    void search(int id, const std::string& name) const {
        long long wait = 0;
        bool found = false;
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const Ticket& t = queue[i];
            if (id ? t.id == id : t.name == name) {
                found = true;
                std::cout << '#' << t.id << " position " << i+1
                          << ", estimated wait " << wait << " min\n";
            }
            wait += t.minutes;
        }
        if (!found) std::cout << "Ticket not found\n";
    }
    void load(const std::string& path) {
        auto snapshot = readCsv(path);
        TicketQueue replacement;
        for (auto& t : snapshot.tickets) replacement.insert(replacement.size(),std::move(t));
        queue = std::move(replacement);
        nextId = std::max(nextId,snapshot.nextId);
        history = ActionStack{};
        served.clear();
        std::cout << "Loaded " << queue.size() << " tickets\n";
    }
    void save(const std::string& path) const {
        std::ofstream output(path);
        output << header << '\n';
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const auto& t = queue[i];
            output << t.id << ',' << csvField(t.name) << ',' << csvField(t.category)
                   << ',' << t.minutes << ',' << t.arrival << '\n';
        }
        output.close();
        if (!output) throw std::runtime_error("Cannot save: " + path);
        std::cout << "Saved " << queue.size() << " tickets\n";
    }
};

void simulate(const std::string& filename) {
    auto tickets = readCsv(filename).tickets;
    std::stable_sort(tickets.begin(),tickets.end(),[](const Ticket& a,const Ticket& b) {
        return a.arrival < b.arrival;
    });
    for (int agents : {1,2}) {
        std::vector<long long> available(agents,0);
        TicketQueue queue;
        for (const auto& t : tickets) queue.insert(queue.size(),t);
        long long total = 0, longest = 0;
        while (queue.size() != 0) {
            Ticket t = queue.remove(0);
            auto agent = std::min_element(available.begin(),available.end());
            long long start = std::max<long long>(*agent,t.arrival);
            long long wait = start - t.arrival;
            total += wait;
            longest = std::max(longest,wait);
            *agent = start + t.minutes;
        }
        std::cout << agents << (agents == 1 ? " agent" : " agents") << ": "
                  << tickets.size() << " tickets, average wait " << std::fixed
                  << std::setprecision(2)
                  << (tickets.empty() ? 0.0 : static_cast<double>(total)/tickets.size())
                  << " min, longest wait " << longest << " min\n";
    }
}

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string(argv[1]) == "--simulate") {
            simulate(argv[2]);
            return 0;
        }
        if (argc != 1) throw std::runtime_error("Usage: helpdesk [--simulate FILE]");
        HelpDesk desk;
        for (std::string line; std::getline(std::cin,line);) {
            std::istringstream input(line);
            std::string command, first, second, third;
            if (!(input >> command)) continue;
            try {
                if (command == "quit") break;
                if (command == "print") desk.print();
                else if (command == "serve") desk.serve();
                else if (command == "undo") desk.undo();
                else if (command == "add" &&
                         input >> std::quoted(first) >> std::quoted(second) >> third)
                    desk.add(first,second,number(third,1));
                else if (command == "cancel" && input >> first) desk.cancel(number(first,1));
                else if (command == "search" && input >> first >> std::quoted(second)) {
                    if (first == "id") desk.search(number(second,1),"");
                    else if (first == "name") desk.search(0,second);
                    else throw std::runtime_error("Expected search id or search name");
                } else if (command == "load" && input >> std::quoted(first)) desk.load(first);
                else if (command == "save" && input >> std::quoted(first)) desk.save(first);
                else std::cout << "Invalid command or missing arguments\n";
            } catch (const std::exception& e) { std::cout << "Error: " << e.what() << '\n'; }
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
