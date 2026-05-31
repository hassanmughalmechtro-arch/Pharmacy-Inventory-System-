// Pharmacy Inventory System - PC Side (Windows)
// Compile: g++ pharmacy_pc.cpp -o pharmacy_pc.exe

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <windows.h>
using namespace std;

const string CSV_FILE   = "data.csv";
const string HEADER     = "MedicineID,Name,Manufacturer,ExpiryDate,StockQty,PriceRs,Category";
const string COM_PORT   = "\\\\.\\COM3";  // <- Change to your COM port

HANDLE hSerial = INVALID_HANDLE_VALUE;

// ---------- Serial Functions ----------

bool openSerialPort() {
    hSerial = CreateFileA(COM_PORT.c_str(), GENERIC_READ | GENERIC_WRITE,
                          0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSerial == INVALID_HANDLE_VALUE) return false;

    DCB dcb = {0};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(hSerial, &dcb);
    dcb.BaudRate = CBR_115200; dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT; dcb.Parity = NOPARITY;
    SetCommState(hSerial, &dcb);

    COMMTIMEOUTS t = {50, 10, 3000, 0, 0};
    SetCommTimeouts(hSerial, &t);
    return true;
}

void serialWrite(const string& msg) {
    string s = msg + "\n"; DWORD w;
    WriteFile(hSerial, s.c_str(), s.size(), &w, NULL);
}

string serialRead() {
    string res; char ch; DWORD r;
    while (ReadFile(hSerial, &ch, 1, &r, NULL) && r > 0) {
        if (ch == '\n') break;
        if (ch != '\r') res += ch;
    }
    return res;
}

string getKeyFromESP32() {
    if (hSerial == INVALID_HANDLE_VALUE) return "MED-000";
    serialWrite("SEND_KEY");
    Sleep(300);
    string id = serialRead();
    return id.empty() ? "MED-ERR" : id;
}

// ---------- Database Functions ----------

// Creates data.csv with headers if it doesn't exist
void initializeDatabase() {
    ifstream f(CSV_FILE);
    if (!f.good()) {
        ofstream nf(CSV_FILE);
        nf << HEADER << endl;
        cout << "[DB] data.csv created." << endl;
    } else {
        cout << "[DB] data.csv found." << endl;
    }
}

// Returns true if ID is not already in the CSV
bool isUnique(const string& id) {
    ifstream f(CSV_FILE); string line;
    while (getline(f, line))
        if (line.substr(0, id.size()) == id && line[id.size()] == ',')
            return false;
    return true;
}

// Appends a new record to data.csv
void appendRecord(const string& data) {
    ofstream f(CSV_FILE, ios::app);
    f << data << endl;
    cout << "[DB] Record added." << endl;
}

// Sequential search — returns matching line or ""
string searchByID(const string& id) {
    ifstream f(CSV_FILE); string line;
    getline(f, line); // skip header
    while (getline(f, line))
        if (line.substr(0, id.size()) == id && line[id.size()] == ',')
            return line;
    return "";
}

// Updates or deletes a record using a temp file
void updateRecord(const string& id, const string& newData) {
    ifstream in(CSV_FILE); ofstream tmp("tmp.csv");
    string line; bool found = false;
    while (getline(in, line)) {
        bool match = (line.substr(0, id.size()) == id && line[id.size()] == ',');
        if (match) {
            found = true;
            if (!newData.empty()) { tmp << newData << endl; cout << "[DB] Updated.\n"; }
            else cout << "[DB] Deleted.\n";
        } else tmp << line << endl;
    }
    in.close(); tmp.close();
    if (!found) { cout << "[DB] ID not found.\n"; remove("tmp.csv"); return; }
    remove(CSV_FILE.c_str());
    rename("tmp.csv", CSV_FILE.c_str());
}

// ---------- Display ----------

void printRecord(const string& line) {
    if (line.empty()) { cout << "  Not found.\n"; return; }
    stringstream ss(line);
    string f[7]; for (int i = 0; i < 7; i++) getline(ss, f[i], ',');
    string labels[] = {"ID","Name","Manufacturer","Expiry","Stock","Price(Rs)","Category"};
    cout << "  --------------------------\n";
    for (int i = 0; i < 7; i++)
        cout << "  " << labels[i] << ": " << f[i] << "\n";
    cout << "  --------------------------\n";
}

void viewAll() {
    ifstream f(CSV_FILE); string line; int n = 0;
    getline(f, line); // skip header
    while (getline(f, line)) if (!line.empty()) { printRecord(line); n++; }
    cout << "  Total: " << n << " records.\n";
}

// ---------- Menu Actions ----------

void addMedicine() {
    string id = getKeyFromESP32();
    cout << "[ESP32] ID: " << id << endl;
    if (!isUnique(id)) { cout << "[DB] Duplicate ID. Abort.\n"; return; }
    string name, mfr, exp, qty, price, cat;
    cin.ignore();
    cout << "Name: ";          getline(cin, name);
    cout << "Manufacturer: ";  getline(cin, mfr);
    cout << "Expiry (MM/YYYY): "; getline(cin, exp);
    cout << "Stock Qty: ";     getline(cin, qty);
    cout << "Price (Rs): ";    getline(cin, price);
    cout << "Category: ";      getline(cin, cat);
    appendRecord(id+","+name+","+mfr+","+exp+","+qty+","+price+","+cat);
}

void searchMedicine() {
    cout << "Enter Medicine ID: "; string id; cin >> id;
    printRecord(searchByID(id));
}

void updateMedicine() {
    cout << "Enter Medicine ID: "; string id; cin >> id;
    string rec = searchByID(id);
    if (rec.empty()) { cout << "[DB] Not found.\n"; return; }
    printRecord(rec);
    cout << "1. Update  2. Delete\nChoice: "; int c; cin >> c;
    if (c == 2) { updateRecord(id, ""); return; }
    string name, mfr, exp, qty, price, cat;
    cin.ignore();
    cout << "New Name: ";         getline(cin, name);
    cout << "New Manufacturer: "; getline(cin, mfr);
    cout << "New Expiry: ";       getline(cin, exp);
    cout << "New Stock Qty: ";    getline(cin, qty);
    cout << "New Price (Rs): ";   getline(cin, price);
    cout << "New Category: ";     getline(cin, cat);
    updateRecord(id, id+","+name+","+mfr+","+exp+","+qty+","+price+","+cat);
}

// ---------- Main ----------

int main() {
    cout << "=== Pharmacy Inventory System ===\n";
    initializeDatabase();

    if (openSerialPort()) { cout << "[Serial] ESP32 connected.\n"; Sleep(2000); }
    else cout << "[Serial] ESP32 not found. Offline mode.\n";

    int ch = 0;
    while (ch != 5) {
        cout << "\n1. Add  2. Search  3. Update/Delete  4. View All  5. Exit\nChoice: ";
        cin >> ch;
        if      (ch == 1) addMedicine();
        else if (ch == 2) searchMedicine();
        else if (ch == 3) updateMedicine();
        else if (ch == 4) viewAll();
        else if (ch == 5) cout << "Bye!\n";
        else cout << "Invalid.\n";
    }

    if (hSerial != INVALID_HANDLE_VALUE) CloseHandle(hSerial);
    return 0;
}
