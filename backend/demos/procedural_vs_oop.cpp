// backend/demos/procedural_vs_oop.cpp
//
// Syllabus Unit I: "Procedure vs. object-oriented programming".
// The same task solved both ways: "does a new lab booking clash with the
// existing ones?"
//
// Run: build/dev/bin/demo_procedural_vs_oop
#include <iostream>
#include <vector>

#include "exceptions/AppException.hpp"
#include "models/Booking.hpp"
#include "services/ConflictDetection.hpp"

// ============================================================ PROCEDURAL STYLE
// Data and functions are separate. Data is a bare struct of ints, and any
// function can create or modify it - nothing protects its meaning.
struct RawBooking {
    int labId;
    int startMinute;  // minutes after midnight... or since 1970? The type doesn't say.
    int endMinute;
};

bool rawOverlaps(const RawBooking& a, const RawBooking& b) {
    return a.labId == b.labId && a.startMinute < b.endMinute && b.startMinute < a.endMinute;
}

int findClash(const RawBooking list[], int count, const RawBooking& candidate) {
    for (int i = 0; i < count; ++i) {
        if (rawOverlaps(list[i], candidate)) return i;
    }
    return -1;  // "magic value" error signalling
}

// ======================================================================== main
int main() {
    std::cout << "=== Procedural version ===\n";
    const RawBooking existing[] = {{1, 600, 720}, {1, 840, 960}};  // 10-12, 14-16
    const RawBooking request{1, 690, 780};                          // 11:30-13:00
    std::cout << "clash index: " << findClash(existing, 2, request) << '\n';

    const RawBooking nonsense{1, 900, 300};  // ends before it starts - accepted silently!
    std::cout << "a backwards booking was created without any error: " << nonsense.startMinute
              << " -> " << nonsense.endMinute << "\n\n";

    std::cout << "=== Object-oriented version ===\n";
    using namespace crm::models;
    std::vector<Booking> bookings;
    bookings.emplace_back(1, 7, ResourceType::Lab, 1, 1,
                          TimeSlot::parse("2026-11-20 10:00", "2026-11-20 12:00"), "DBMS lab",
                          BookingStatus::Approved);
    bookings.emplace_back(2, 8, ResourceType::Lab, 1, 1,
                          TimeSlot::parse("2026-11-20 14:00", "2026-11-20 16:00"), "OOP lab",
                          BookingStatus::Approved);
    const Booking candidate(0, 9, ResourceType::Lab, 1, 1,
                            TimeSlot::parse("2026-11-20 11:30", "2026-11-20 13:00"), "Project");
    try {
        crm::services::ensureNoConflict(bookings, candidate, 1);
        std::cout << "no conflict\n";
    } catch (const crm::exceptions::BookingConflictException& error) {
        // A named exception with a readable message instead of "-1".
        std::cout << "conflict (HTTP " << error.httpStatus() << "): " << error.what() << '\n';
    }

    try {
        TimeSlot::parse("2026-11-20 15:00", "2026-11-20 05:00");
    } catch (const crm::exceptions::ValidationException& error) {
        // The class refuses to exist in an invalid state.
        std::cout << "backwards slot rejected: " << error.what() << '\n';
    }

    std::cout << "\nSummary: OOP keeps the data and its rules together (encapsulation),\n"
                 "uses meaningful types (DateTime, TimeSlot) instead of bare ints, and\n"
                 "reports errors with exceptions instead of magic return values.\n";
    return 0;
}
