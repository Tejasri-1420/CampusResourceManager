#pragma once
// The four kinds of users (Unit III: inheritance and runtime polymorphism).
//
//   Person            name and email
//     └── User        id and role; pure virtual functions = abstract class
//           ├── Student, Faculty, Technician, Admin
#include <memory>
#include <string>

namespace labops {

enum class Role { Student, Faculty, Technician, Admin };

std::string roleToString(Role role);           // Role::Student -> "STUDENT"
Role roleFromString(const std::string& text);  // throws ValidationError

class Person {
public:
    Person(std::string name, std::string email);
    virtual ~Person() = default;  // virtual, so deleting through a base pointer is safe

    const std::string& name() const { return name_; }
    const std::string& email() const { return email_; }

protected:  // derived classes can use these directly
    std::string name_;
    std::string email_;
};

class User : public Person {
public:
    User(int id, std::string name, std::string email, Role role);
    User(const User& other);  // copy constructor (keeps the object count right)
    ~User() override;

    int id() const { return id_; }
    Role role() const { return role_; }

    // Each kind of user answers these differently: runtime polymorphism.
    virtual std::string title() const = 0;      // pure virtual
    virtual int maxActiveBookings() const = 0;  // pure virtual
    virtual bool needsApproval() const { return false; }  // must a teacher approve my bookings?
    virtual bool canApprove() const { return false; }     // may I approve other people's bookings?
    virtual bool canRepair() const { return false; }      // may I work on repair tickets?
    virtual bool canManage() const { return false; }      // may I add equipment, labs and users?

    // Unit I: a static member is shared by all objects of the class
    static int liveObjects() { return liveObjects_; }

private:
    int id_;
    Role role_;
    static int liveObjects_;
};

class Student : public User {
public:
    Student(int id, std::string name, std::string email);
    std::string title() const override { return "Student"; }
    int maxActiveBookings() const override { return 3; }
    bool needsApproval() const override { return true; }
};

class Faculty : public User {
public:
    Faculty(int id, std::string name, std::string email);
    std::string title() const override { return "Faculty"; }
    int maxActiveBookings() const override { return 10; }
    bool canApprove() const override { return true; }
};

class Technician : public User {
public:
    Technician(int id, std::string name, std::string email);
    std::string title() const override { return "Technician"; }
    int maxActiveBookings() const override { return 5; }
    bool canRepair() const override { return true; }
};

class Admin : public User {
public:
    Admin(int id, std::string name, std::string email);
    std::string title() const override { return "Administrator"; }
    int maxActiveBookings() const override { return 10; }
    bool canApprove() const override { return true; }
    bool canRepair() const override { return true; }
    bool canManage() const override { return true; }
};

// Creates the right derived class for a role (dynamic memory, Unit II).
std::shared_ptr<User> makeUser(int id, const std::string& name, const std::string& email, Role role);

}  // namespace labops
