



#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <limits>
#include <cstdlib>
using namespace std;


int readInt(const string& prompt) {
    int x;
    while (true) {
        cout << prompt;
        if (cin >> x) {
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            return x;
        }
        if (cin.eof()) exit(0);
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Invalid input, enter a number.\n";
    }
}

string readLine(const string& prompt) {
    string s;
    cout << prompt;
    if (!getline(cin, s)) exit(0);
    return s;
}




struct Line {
    string text;
    Line* prev;
    Line* next;
    Line(const string& t) : text(t), prev(nullptr), next(nullptr) {}
};


struct Change {
    int index;           
    string oldText;      
    string newText;      
};

enum ActionType { INSERT_LINE, DELETE_LINE, EDIT_LINE };

struct Action {
    ActionType type;
    vector<Change> changes;   
};


class ActionStack {
    struct SNode {
        Action data;
        SNode* next;
        SNode(const Action& a) : data(a), next(nullptr) {}
    };
    SNode* topNode;

public:
    ActionStack() : topNode(nullptr) {}
    ~ActionStack() { clear(); }

    void push(const Action& a) {
        SNode* n = new SNode(a);
        n->next = topNode;
        topNode = n;
    }

    bool pop(Action& out) {
        if (!topNode) return false;     
        SNode* t = topNode;
        out = t->data;
        topNode = t->next;
        delete t;
        return true;
    }

    bool isEmpty() const { return topNode == nullptr; }

    void clear() {
        while (topNode) {
            SNode* t = topNode;
            topNode = t->next;
            delete t;
        }
    }
};


class Document {
    Line* head;
    Line* tail;
    int count;
    Line* cursor;
    int cursorIdx;

    
    Line* getNode(int idx) const {
        if (idx < 1 || idx > count) return nullptr;
        if (idx <= count / 2) {
            Line* t = head;
            for (int i = 1; i < idx; i++) t = t->next;
            return t;
        }
        Line* t = tail;
        for (int i = count; i > idx; i--) t = t->prev;
        return t;
    }

public:
    Document() : head(nullptr), tail(nullptr), count(0), cursor(nullptr), cursorIdx(0) {}
    ~Document() { clear(); }

    int size() const { return count; }
    int cursorLine() const { return cursorIdx; }

    void gotoLine(int idx) {
        Line* n = getNode(idx);
        if (n) { cursor = n; cursorIdx = idx; }
    }

    bool moveUp() {
        if (cursor && cursor->prev) { cursor = cursor->prev; cursorIdx--; return true; }
        return false;
    }

    bool moveDown() {
        if (cursor && cursor->next) { cursor = cursor->next; cursorIdx++; return true; }
        return false;
    }

    
    void insertAt(int idx, const string& text) {
        Line* n = new Line(text);
        if (count == 0) {
            head = tail = n;
        }
        else if (idx == 1) {                 
            n->next = head;
            head->prev = n;
            head = n;
        }
        else if (idx == count + 1) {         
            n->prev = tail;
            tail->next = n;
            tail = n;
        }
        else {                               
            Line* after = getNode(idx);        
            n->prev = after->prev;
            n->next = after;
            after->prev->next = n;
            after->prev = n;
        }
        count++;
        gotoLine(idx);
    }

    
    string removeAt(int idx) {
        Line* n = getNode(idx);
        if (!n) return "";
        string old = n->text;
        if (n->prev) n->prev->next = n->next; else head = n->next;
        if (n->next) n->next->prev = n->prev; else tail = n->prev;
        delete n;
        count--;
        if (count == 0) { cursor = nullptr; cursorIdx = 0; }
        else gotoLine(idx > count ? count : idx);
        return old;
    }

    string getText(int idx) const {
        Line* n = getNode(idx);
        return n ? n->text : "";
    }

    void setText(int idx, const string& text) {
        Line* n = getNode(idx);
        if (n) n->text = text;
    }

    void display() const {
        cout << "\n------------- DOCUMENT -------------\n";
        if (!head) cout << "  (Document is empty yet)\n";
        int i = 1;
        for (Line* t = head; t; t = t->next, i++)
            cout << (i == cursorIdx ? "> " : "  ") << i << ": " << t->text << "\n";
        cout << "------------------------------------\n";
    }

    
    int findWord(const string& word) const {
        int found = 0, i = 1;
        for (Line* t = head; t; t = t->next, i++) {
            if (t->text.find(word) != string::npos) {
                cout << "  Line " << i << ": " << t->text << "\n";
                found++;
            }
        }
        return found;
    }

    
    vector<Change> replaceAll(const string& from, const string& to) {
        vector<Change> changes;
        int i = 1;
        for (Line* t = head; t; t = t->next, i++) {
            string s = t->text;
            size_t pos = 0;
            while ((pos = s.find(from, pos)) != string::npos) {
                s.replace(pos, from.length(), to);
                pos += to.length();
            }
            if (s != t->text) {
                changes.push_back({ i, t->text, s });
                t->text = s;
            }
        }
        return changes;
    }

    void stats(int& lines, int& words, int& chars) const {
        lines = count; words = 0; chars = 0;
        for (Line* t = head; t; t = t->next) {
            chars += (int)t->text.length();
            stringstream ss(t->text);
            string w;
            while (ss >> w) words++;
        }
    }

    bool saveToFile(const string& filename) const {
        ofstream out(filename.c_str());
        if (!out) return false;
        for (Line* t = head; t; t = t->next) out << t->text << "\n";
        return true;
    }

    void clear() {
        while (head) {
            Line* t = head;
            head = head->next;
            delete t;
        }
        tail = nullptr; cursor = nullptr;
        count = 0; cursorIdx = 0;
    }
};


class Editor {
    Document doc;
    ActionStack undoStack;
    ActionStack redoStack;
    string clipboard;
    bool hasClipboard;

    void record(const Action& a) {
        undoStack.push(a);
        redoStack.clear();      
    }

    void applyUndo(const Action& a) {
        switch (a.type) {
        case INSERT_LINE: doc.removeAt(a.changes[0].index); break;
        case DELETE_LINE: doc.insertAt(a.changes[0].index, a.changes[0].oldText); break;
        case EDIT_LINE:
            for (size_t i = 0; i < a.changes.size(); i++)
                doc.setText(a.changes[i].index, a.changes[i].oldText);
            doc.gotoLine(a.changes[0].index);
            break;
        }
    }

    void applyRedo(const Action& a) {
        switch (a.type) {
        case INSERT_LINE: doc.insertAt(a.changes[0].index, a.changes[0].newText); break;
        case DELETE_LINE: doc.removeAt(a.changes[0].index); break;
        case EDIT_LINE:
            for (size_t i = 0; i < a.changes.size(); i++)
                doc.setText(a.changes[i].index, a.changes[i].newText);
            doc.gotoLine(a.changes[0].index);
            break;
        }
    }

    void insertAfterCursor(const string& text) {
        int idx = (doc.size() == 0) ? 1 : doc.cursorLine() + 1;
        doc.insertAt(idx, text);
        Action a;
        a.type = INSERT_LINE;
        a.changes.push_back({ idx, "", text });
        record(a);
        cout << "Line inserted at position " << idx << ".\n";
    }

public:
    Editor() : hasClipboard(false) {}

    void show() const { doc.display(); }

    void insertLine() {
        string text = readLine("Enter text: ");
        insertAfterCursor(text);
    }

    void editLine() {
        if (doc.size() == 0) { cout << "Document is empty.\n"; return; }
        int idx = doc.cursorLine();
        string old = doc.getText(idx);
        cout << "Current text: " << old << "\n";
        string text = readLine("Enter new text: ");
        doc.setText(idx, text);
        Action a;
        a.type = EDIT_LINE;
        a.changes.push_back({ idx, old, text });
        record(a);
        cout << "Line " << idx << " edited.\n";
    }

    void deleteLine() {
        if (doc.size() == 0) { cout << "Document is empty.\n"; return; }
        int idx = doc.cursorLine();
        string old = doc.removeAt(idx);
        Action a;
        a.type = DELETE_LINE;
        a.changes.push_back({ idx, old, "" });
        record(a);
        cout << "Line " << idx << " deleted.\n";
    }

    void undo() {
        Action a;
        if (!undoStack.pop(a)) { cout << "Nothing to undo.\n"; return; }
        applyUndo(a);
        redoStack.push(a);
        cout << "Undo done.\n";
    }

    void redo() {
        Action a;
        if (!redoStack.pop(a)) { cout << "Nothing to redo.\n"; return; }
        applyRedo(a);
        undoStack.push(a);
        cout << "Redo done.\n";
    }

    void moveUp() {
        if (doc.size() == 0) { cout << "Document is empty.\n"; return; }
        if (!doc.moveUp()) cout << "Already at the first line.\n";
        else cout << "Cursor moved to line " << doc.cursorLine() << ".\n";
    }

    void moveDown() {
        if (doc.size() == 0) { cout << "Document is empty.\n"; return; }
        if (!doc.moveDown()) cout << "Already at the last line.\n";
        else cout << "Cursor moved to line " << doc.cursorLine() << ".\n";
    }

    void gotoLine() {
        int n = readInt("Enter line number: ");
        if (n < 1 || n > doc.size()) { cout << "Invalid line number.\n"; return; }
        doc.gotoLine(n);
        cout << "Cursor moved to line " << n << ".\n";
    }

    void findWord() {
        string w = readLine("Enter word to find: ");
        if (w.empty()) { cout << "Nothing to search.\n"; return; }
        cout << "Search results:\n";
        int n = doc.findWord(w);
        if (n == 0) cout << "  Word not found.\n";
        else cout << "  Found in " << n << " line(s).\n";
    }

    void replaceWord() {
        string from = readLine("Enter word to replace: ");
        if (from.empty()) { cout << "Nothing to replace.\n"; return; }
        string to = readLine("Enter new word: ");
        vector<Change> changes = doc.replaceAll(from, to);
        if (changes.empty()) { cout << "Word not found.\n"; return; }
        Action a;
        a.type = EDIT_LINE;
        a.changes = changes;
        record(a);
        cout << "Replaced in " << changes.size() << " line(s).\n";
    }

    void copyLine() {
        if (doc.size() == 0) { cout << "Document is empty.\n"; return; }
        clipboard = doc.getText(doc.cursorLine());
        hasClipboard = true;
        cout << "Line " << doc.cursorLine() << " copied.\n";
    }

    void pasteLine() {
        if (!hasClipboard) { cout << "Clipboard is empty.\n"; return; }
        insertAfterCursor(clipboard);
    }

    void showStats() const {
        int lines, words, chars;
        doc.stats(lines, words, chars);
        cout << "Lines: " << lines << " | Words: " << words
            << " | Characters: " << chars << "\n";
    }

    void saveFile() {
        string name = readLine("Enter file name (e.g. notes.txt): ");
        if (name.empty()) name = "document.txt";
        if (doc.saveToFile(name)) cout << "Saved to " << name << ".\n";
        else cout << "Could not save the file.\n";
    }

    void openFile() {
        string name = readLine("Enter file name to open: ");
        ifstream in(name.c_str());
        if (!in) { cout << "File not found.\n"; return; }
        doc.clear();
        undoStack.clear();
        redoStack.clear();
        string line;
        while (getline(in, line)) {
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            doc.insertAt(doc.size() + 1, line);
        }
        if (doc.size() > 0) doc.gotoLine(1);
        cout << "Opened " << name << " (" << doc.size() << " lines).\n";
    }
};


void showMenu() {
    cout << "\n============= TEXT EDITOR MENU =============\n"
        << " 1. Insert line\n"
        << " 2. Edit current line\n"
        << " 3. Delete current line\n"
        << " 4. Undo\n"
        << " 5. Redo\n"
        << " 6. Move cursor up\n"
        << " 7. Move cursor down\n"
        << " 8. Go to line number\n"
        << " 9. Find word\n"
        << "10. Replace word (all lines)\n"
        << "11. Copy current line\n"
        << "12. Paste line (after cursor)\n"
        << "13. Word and line count\n"
        << "14. Save file\n"
        << "15. Open file\n"
        << " 0. Exit\n"
        << "============================================\n";
}

int main() {
    Editor ed;
    int choice;
    do {
        ed.show();
        showMenu();
        choice = readInt("Enter your choice: ");
        switch (choice) {
        case 1:  ed.insertLine(); break;
        case 2:  ed.editLine(); break;
        case 3:  ed.deleteLine(); break;
        case 4:  ed.undo(); break;
        case 5:  ed.redo(); break;
        case 6:  ed.moveUp(); break;
        case 7:  ed.moveDown(); break;
        case 8:  ed.gotoLine(); break;
        case 9:  ed.findWord(); break;
        case 10: ed.replaceWord(); break;
        case 11: ed.copyLine(); break;
        case 12: ed.pasteLine(); break;
        case 13: ed.showStats(); break;
        case 14: ed.saveFile(); break;
        case 15: ed.openFile(); break;
        case 0:  cout << "Goodbye!Hope we will not meet again \n"; break;
        default: cout << "Invalid choice, try again.\n";
        }
    } while (choice != 0);

    return 0;
}