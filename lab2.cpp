#include <iostream>
#include <string>
#include <vector>
#include <stack>
#include <cctype>
#include <unordered_map>
#include <sstream>
#include <iomanip>

using namespace std;

// -------------------- Tokenizer (very small lexer for Lab2) --------------------
enum class TokType {
	ID,
	NUM,
	PLUS,
	MUL,
	LPAREN,
	RPAREN,
	END,
	INVALID
};

struct Token {
	TokType type;
	string lexeme;
};

static string tokName(TokType t) {
	switch (t) {
	case TokType::ID:     return "id";
	case TokType::NUM:    return "num";
	case TokType::PLUS:   return "+";
	case TokType::MUL:    return "*";
	case TokType::LPAREN: return "(";
	case TokType::RPAREN: return ")";
	case TokType::END:    return "$";
	default:              return "invalid";
	}
}

static bool isIdStart(char c) { return std::isalpha((unsigned char)c) || c == '_'; }
static bool isIdChar(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

static vector<Token> tokenize(const string& input, string& err) {
	vector<Token> tokens;
	err.clear();

	size_t i = 0;
	while (i < input.size()) {
		char c = input[i];
		if (isspace((unsigned char)c)) { i++; continue; }

		if (isIdStart(c)) {
			size_t j = i + 1;
			while (j < input.size() && isIdChar(input[j])) j++;
			tokens.push_back({ TokType::ID, input.substr(i, j - i) });
			i = j;
			continue;
		}
		if (isdigit((unsigned char)c)) {
			size_t j = i + 1;
			while (j < input.size() && isdigit((unsigned char)input[j])) j++;
			tokens.push_back({ TokType::NUM, input.substr(i, j - i) });
			i = j;
			continue;
		}

		switch (c) {
		case '+': tokens.push_back({ TokType::PLUS, "+" }); i++; break;
		case '*': tokens.push_back({ TokType::MUL, "*" });  i++; break;
		case '(': tokens.push_back({ TokType::LPAREN, "(" }); i++; break;
		case ')': tokens.push_back({ TokType::RPAREN, ")" }); i++; break;
		default:
			err = string("Invalid character: '") + c + "'";
			tokens.push_back({ TokType::INVALID, string(1, c) });
			return tokens;
		}
	}

	tokens.push_back({ TokType::END, "$" });
	return tokens;
}



static bool isNonTerminal(const string& sym) {
	return sym == "E" || sym == "E'" || sym == "T" || sym == "T'" || sym == "F";
}

static string tokenToTerminal(const Token& tk) {
	return tokName(tk.type); // id/num/+/*/( /)/$
}

struct Production {
	string left;
	vector<string> right; // empty means epsilon
};

static string rhsToString(const vector<string>& rhs) {
	if (rhs.empty()) return "ε";
	ostringstream oss;
	for (size_t i = 0; i < rhs.size(); i++) {
		if (i) oss << ' ';
		oss << rhs[i];
	}
	return oss.str();
}

static string stackToString(stack<string> st) {
	// print from bottom->top, but stack is top->bottom; reverse by popping
	vector<string> v;
	while (!st.empty()) { v.push_back(st.top()); st.pop(); }
	// now v is top->bottom, reverse for bottom->top
	reverse(v.begin(), v.end());
	ostringstream oss;
	for (auto& s : v) oss << s << ' ';
	return oss.str();
}

static string inputToString(const vector<Token>& tokens, size_t pos) {
	ostringstream oss;
	for (size_t i = pos; i < tokens.size(); i++) {
		oss << tokenToTerminal(tokens[i]) << ' ';
	}
	return oss.str();
}

int main() {
	ios::sync_with_stdio(false);
	cin.tie(nullptr);

	cout << "LL(1) Syntax Parser (Expression Grammar)\n";
	cout << "Supported: id, num, +, *, (, )\n";
	cout << "Example: (a+12)*b+3\n";
	cout << "Input one line:\n> ";

	string line;
	getline(cin, line);

	string lexErr;
	vector<Token> tokens = tokenize(line, lexErr);
	if (!lexErr.empty()) {
		cout << "[Lexer Error] " << lexErr << "\n";
		return 0;
	}

	// Build LL(1) parsing table: M[NonTerminal][Terminal] = production (right side)
	// We'll store as map key: (A, a) => rhs vector
	// terminals: id, num, +, *, (, ), $
	unordered_map<string, unordered_map<string, vector<string>>> M;

	// E -> T E'  for FIRST(E) = {(, id, num}
	M["E"]["("] = { "T", "E'" };
	M["E"]["id"] = { "T", "E'" };
	M["E"]["num"] = { "T", "E'" };

	// E' -> + T E' for '+'
	M["E'"]["+"] = { "+", "T", "E'" };
	// E' -> ε for FOLLOW(E') = { ')', '$' }
	M["E'"][")"] = { };   // epsilon
	M["E'"]["$"] = { };   // epsilon

	// T -> F T' for FIRST(T) = {(, id, num}
	M["T"]["("] = { "F", "T'" };
	M["T"]["id"] = { "F", "T'" };
	M["T"]["num"] = { "F", "T'" };

	// T' -> * F T' for '*'
	M["T'"]["*"] = { "*", "F", "T'" };
	// T' -> ε for FOLLOW(T') = { '+', ')', '$' }
	M["T'"]["+"] = { };   // epsilon
	M["T'"][")"] = { };   // epsilon
	M["T'"]["$"] = { };   // epsilon

	// F -> ( E ) for '('
	M["F"]["("] = { "(", "E", ")" };
	// F -> id for 'id'
	M["F"]["id"] = { "id" };
	// F -> num for 'num'
	M["F"]["num"] = { "num" };

	// LL(1) parsing algorithm
	stack<string> st;
	st.push("$");
	st.push("E");

	size_t pos = 0;

	cout << "\nTokens: ";
	for (auto& t : tokens) cout << tokenToTerminal(t) << ' ';
	cout << "\n\n";

	cout << left << setw(30) << "Stack"
		<< left << setw(30) << "Input"
		<< "Action\n";
	cout << string(80, '-') << "\n";

	vector<string> derivations; // store used productions

	while (!st.empty()) {
		string X = st.top();
		string a = tokenToTerminal(tokens[pos]);

		cout << left << setw(30) << stackToString(st)
			<< left << setw(30) << inputToString(tokens, pos);

		if (X == "$" && a == "$") {
			cout << "ACCEPT\n";
			break;
		}

		if (!isNonTerminal(X)) {
			// X is terminal
			if (X == a) {
				cout << "match '" << a << "'\n";
				st.pop();
				pos++;
			}
			else {
				cout << "ERROR: expected '" << X << "' but got '" << a << "'\n";
				return 0;
			}
		}
		else {
			// X is non-terminal: consult table
			if (M.count(X) && M[X].count(a)) {
				vector<string> rhs = M[X][a];
				cout << X << " -> " << rhsToString(rhs) << "\n";
				derivations.push_back(X + " -> " + rhsToString(rhs));

				st.pop();
				// push rhs in reverse order (if not epsilon)
				for (int i = (int)rhs.size() - 1; i >= 0; i--) {
					st.push(rhs[i]);
				}
			}
			else {
				cout << "ERROR: no rule for (" << X << ", " << a << ")\n";
				return 0;
			}
		}
	}

	cout << "\nDerivations used (Top-down expansions):\n";
	for (size_t i = 0; i < derivations.size(); i++) {
		cout << (i + 1) << ". " << derivations[i] << "\n";
	}

	cout << "\nDone.\n";
	return 0;
}
