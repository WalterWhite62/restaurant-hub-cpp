#pragma once
#include <iostream>
#include <string>
#include "../DataStructures/HashMap.h"
#include "../Models/User.h"

class AuthManager {
private:
    HashMap<std::string, User> users;   // username -> user (fast lookup)

public:
    AuthManager() {
        // starter accounts, so you can log in the first time
        addUser("admin", "admin123", Role::ADMIN);
        addUser("waiter", "waiter123", Role::WAITER);
        addUser("chef", "chef123", Role::CHEF);
        addUser("cashier", "cashier123", Role::CASHIER);
    }

    AuthManager(const AuthManager&) = delete;
    AuthManager& operator=(const AuthManager&) = delete;

    // returns false if the name or password is empty, or the username is taken
    bool addUser(const std::string& username, const std::string& password, Role role) {
        if (username.empty() || password.empty()) return false;
        if (users.contains(username)) return false;
        users.insert(username, User(username, password, role));
        return true;
    }

    // on success, fills 'loggedIn' with the user and returns true
    bool login(const std::string& username, const std::string& password, User& loggedIn) {
        User* user = users.find(username);
        if (user == nullptr) return false;
        if (!user->checkPassword(password)) return false;
        loggedIn = *user;               // copy it right away
        return true;
    }

    int userCount() const { return users.size(); }
};