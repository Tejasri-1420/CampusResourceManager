// backend/demos/tokens_and_casts.cpp
//
// Syllabus Unit I "Tokens" and Unit IV "Casting".
//
// Run: build/dev/bin/demo_tokens_and_casts
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>

#include "models/Enums.hpp"
#include "models/Faculty.hpp"
#include "models/Student.hpp"
#include "models/UserFactory.hpp"

namespace {

// Pretend this is an old C library function: it takes `char*` (non-const)
// but only READS the text.
std::size_t legacyCountVowels(char* text) {
    std::size_t count = 0;
    for (; *text != '\0'; ++text) {
        if (std::strchr("aeiouAEIOU", *text) != nullptr) ++count;
    }
    return count;
}

}  // namespace

int main() {
    // ---------------------------------------------------------------- tokens
    // A TOKEN is the smallest unit the compiler reads. This statement:
    //
    //     const int maxActive = student.maxActiveBookings() + 2;
    //
    // is split into these tokens:
    std::cout << "Tokens in:  const int maxActive = student.maxActiveBookings() + 2;\n";
    const char* tokens[][2] = {
        {"const", "keyword"},          {"int", "keyword"},
        {"maxActive", "identifier"},   {"=", "operator"},
        {"student", "identifier"},     {".", "operator (member access)"},
        {"maxActiveBookings", "identifier"}, {"(", "punctuator"},
        {")", "punctuator"},           {"+", "operator"},
        {"2", "literal (integer)"},    {";", "punctuator"},
    };
    for (const auto& token : tokens) {
        std::cout << "  " << std::left << std::setw(20) << token[0] << token[1] << '\n';
    }

    // ------------------------------------------------------------- casting
    using namespace crm::models;
    std::cout << "\nCasts:\n";

    // static_cast: a conversion the compiler can check (enum -> int).
    const int urgency = static_cast<int>(Priority::Critical);
    std::cout << "  static_cast<int>(Priority::Critical) = " << urgency << '\n';

    // dynamic_cast: checked at RUNTIME through the virtual table.
    UserData data;
    data.role = Role::Faculty;
    data.id = 9;
    data.fullName = "Dr. Meena Iyer";
    data.email = "meena@college.edu";
    data.designation = "Professor";
    std::unique_ptr<User> user = createUser(data);
    std::cout << "  dynamic_cast<Faculty*>  -> " << (dynamic_cast<Faculty*>(user.get()) ? "ok" : "nullptr")
              << '\n';
    std::cout << "  dynamic_cast<Student*>  -> " << (dynamic_cast<Student*>(user.get()) ? "ok" : "nullptr")
              << '\n';

    // const_cast: removes const. Only safe because legacyCountVowels does
    // not modify the text. Writing through it would be undefined behaviour.
    const std::string name = user->fullName();
    std::cout << "  const_cast for a legacy API: vowels in '" << name
              << "' = " << legacyCountVowels(const_cast<char*>(name.c_str())) << '\n';

    // reinterpret_cast: re-reads the same bytes as a different type.
    // The app uses it once: SQLite returns text as `const unsigned char*`.
    const unsigned char sqliteStyleText[] = "CSL-101";
    const char* asChars = reinterpret_cast<const char*>(sqliteStyleText);
    std::cout << "  reinterpret_cast<const char*>(unsigned char*) = " << asChars << '\n';
    return 0;
}
