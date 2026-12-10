// backend/demos/memory_and_lifetime.cpp
//
// Syllabus Units I-III: dynamic memory (new/delete, new[]/delete[]),
// constructor/destructor ORDER in an inheritance hierarchy, virtual
// destructors, and why the real application uses smart pointers (RAII).
//
// Run: build/dev/bin/demo_memory_and_lifetime
#include <iostream>
#include <memory>
#include <stdexcept>

#include "models/Student.hpp"
#include "models/User.hpp"

namespace {

// Tiny classes that print when they are built and destroyed.
class Tracer {
public:
    explicit Tracer(const char* name) : name_(name) { std::cout << "  construct " << name_ << '\n'; }
    virtual ~Tracer() { std::cout << "  destroy   " << name_ << '\n'; }

protected:
    const char* name_;
};

class Room : public Tracer {
public:
    Room() : Tracer("Room (base)"), door_("Door (member of LabRoom)") {
        std::cout << "  construct Room body\n";
    }
    ~Room() override { std::cout << "  destroy   Room body\n"; }

private:
    Tracer door_;
};

class LabRoom final : public Room {
public:
    LabRoom() { std::cout << "  construct LabRoom (derived)\n"; }
    ~LabRoom() override { std::cout << "  destroy   LabRoom (derived)\n"; }
};

void riskyStep() { throw std::runtime_error("something failed half-way"); }

}  // namespace

int main() {
    std::cout << "1) Construction runs base -> members -> derived; destruction is the reverse:\n";
    { LabRoom room; }

    std::cout << "\n2) Raw new/delete through a base-class pointer (virtual destructor):\n";
    using namespace crm::models;
    std::cout << "  live users before: " << User::liveObjects() << '\n';
    User* raw = new Student(1, "Ravi Kumar", "ravi@college.edu", "IT", "23IT042", 2);
    std::cout << "  live users after new: " << User::liveObjects() << "  -> " << *raw << '\n';
    delete raw;  // ~Student then ~User run, because ~User is virtual
    raw = nullptr;
    std::cout << "  live users after delete: " << User::liveObjects() << '\n';

    std::cout << "\n3) Arrays: new[] must be paired with delete[]:\n";
    const int days = 7;
    int* hoursBookedPerDay = new int[days]{};  // {} sets all to 0
    hoursBookedPerDay[2] = 5;
    int total = 0;
    for (int i = 0; i < days; ++i) total += *(hoursBookedPerDay + i);  // pointer arithmetic
    std::cout << "  total hours: " << total << '\n';
    delete[] hoursBookedPerDay;

    std::cout << "\n4) The danger of raw pointers: an exception skips `delete`:\n";
    try {
        User* leaked = new Student(2, "Leak Example", "leak@college.edu", "IT", "23IT099", 1);
        riskyStep();     // throws...
        delete leaked;   // ...so this line never runs -> memory leak
    } catch (const std::exception& error) {
        std::cout << "  caught: " << error.what() << " - live users now " << User::liveObjects()
                  << " (one leaked!)\n";
    }

    std::cout << "\n5) The fix used in the real app: std::unique_ptr (RAII):\n";
    const int before = User::liveObjects();
    try {
        auto safe = std::make_unique<Student>(3, "Safe Example", "safe@college.edu", "IT",
                                              "23IT100", 1);
        riskyStep();
    } catch (const std::exception&) {
        // unique_ptr's destructor ran while the exception left the try block.
        std::cout << "  live users: " << User::liveObjects() << " (same as before: " << before
                  << ")\n";
    }
    return 0;
}
