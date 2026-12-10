#pragma once
// Things that can be booked: equipment and labs (Unit III: inheritance).
//
//   Resource          abstract base: code, name, units, status
//     ├── Equipment   e.g. 20 Digital Multimeters
//     └── Lab         a whole room with seats; only staff may book it
#include <iosfwd>
#include <string>

namespace labops {

class User;

enum class Status { Available, Damaged, Retired };

std::string statusToString(Status s);           // "AVAILABLE", "DAMAGED", "RETIRED"
Status statusFromString(const std::string& text);

class Resource {
public:
    Resource(int id, std::string code, std::string name, std::string location, int units, Status status);
    virtual ~Resource() = default;

    int id() const { return id_; }
    const std::string& code() const { return code_; }
    const std::string& name() const { return name_; }
    const std::string& location() const { return location_; }
    int units() const { return units_; }
    Status status() const { return status_; }

    virtual std::string kind() const = 0;            // "EQUIPMENT" or "LAB"
    virtual std::string describe() const;            // one line of text for reports
    virtual bool canBeBookedBy(const User& user) const;

    // Unit II: overloaded operator. "!item" is true when it cannot be booked.
    bool operator!() const { return status_ != Status::Available; }

    friend std::ostream& operator<<(std::ostream& out, const Resource& r);

protected:
    int id_;
    std::string code_;
    std::string name_;
    std::string location_;
    int units_;
    Status status_;
};

class Equipment : public Resource {
public:
    Equipment(int id, std::string code, std::string name, std::string location, int units,
              Status status, std::string category);
    std::string kind() const override { return "EQUIPMENT"; }
    std::string describe() const override;
    const std::string& category() const { return category_; }

private:
    std::string category_;
};

class Lab : public Resource {
public:
    // A lab is always 1 unit: you book the whole room.
    Lab(int id, std::string code, std::string name, std::string location, int seats, Status status);
    std::string kind() const override { return "LAB"; }
    std::string describe() const override;
    bool canBeBookedBy(const User& user) const override;  // students can't book a whole lab
    int seats() const { return seats_; }

private:
    int seats_;
};

}  // namespace labops
