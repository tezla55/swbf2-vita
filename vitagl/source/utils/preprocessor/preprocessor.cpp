
#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <list>
#include <string>
#include <assert.h>
#include <algorithm>
#include <set>
#include <map>
#include <stack>
#include <time.h>
#include "const.h"
#include "expression.h"

#include <vitaGL.h>

using namespace std;

namespace preprocessor
{

const char* tokNames[] = { "<<=", ">>=", "->*",

          "&&", "||", "==", "!=", "<=", ">=", "<<", ">>",
          "++", "--", "->",
          "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", ".*",

          "<", ">", "!", "=", ",", ";", "...", ".", "(",  ")", "{", "}", "[", "]",
          "+", "-", "*", "/", "%", "&", "|", "^", "~", "?", "::", ":", "##",
          "@", "\\",

          "#define", "#undef", "#include", "#if", "#ifdef", "#ifndef", "#elif", "#else", "#endif", "#line", "#error", "#warning", "#pragma" };

const char* names[] = {
  "LESSTHAN2_EQUAL",
  "GREATERTHAN2_EQUAL",
  "MINUS_GREATERTHAN_ASTERISK",
  "AMP2",
  "PIPE2",
  "EQUALS2",
  "EXCLAM_EQUAL",
  "LESSTHAN_EQUAL",
  "GREATERTHAN_EQUAL",
  "LESSTHAN2",
  "GREATERTHAN2",
  "PLUS2",
  "MINUS2",
  "MINUS_GREATERTHAN",
  "PLUS_EQUALS",
  "MINUS_EQUALS",
  "ASTERISK_EQUALS",
  "SLASH_EQUALS",
  "PERCENT_EQUALS",
  "AMP_EQUALS",
  "PIPE_EQUALS",
  "HAT_EQUALS",
  "DOT_ASTERISK",
  "LESSTHAN",
  "GREATERTHAN",
  "EXCLAM",
  "EQUALS",
  "COMMA",
  "SEMICOLON",
  "DOT3",
  "DOT",
  "OPEN_BRACKET",
  "CLOSE_BRACKET",
  "OPEN_BRACE",
  "CLOSE_BRACE",
  "OPEN_SQUARE",
  "CLOSE_SQUARE",
  "PLUS",
  "MINUS",
  "ASTERISK",
  "SLASH",
  "PERCENT",
  "AMP",
  "PIPE",
  "HAT",
  "TILDE",
  "QUESTION",
  "COLON2",
  "COLON",
  "HASH2",
  "AT",
  "BACKSLASH",

  "DEFINE",
  "UNDEF",
  "INCLUDE",
  "IF",
  "IFDEF",
  "IFNDEF",
  "ELIF",
  "ELSE",
  "ENDIF",
  "LINE",
  "ERROR",
  "WARNING",
  "PRAGMA",
  "HASH",

  "NUMBER",
  "IDENTIFIER",
  "STRING",
  "CHAR",
  "WSTRING",
  "WCHAR",

  "UNARY_PLUS",
  "UNARY_MINUS",
  "UNARY_COMPLEMENT",
  "UNARY_NOT",
  "BINARY_PLUS",
  "BINARY_MINUS",
  "BINARY_TIMES",
  "BINARY_DIVIDE",
  "BINARY_AND",
  "BINARY_OR",
  "BINARY_EQUAL",
  "BINARY_NOT_EQUAL",
  "BINARY_LESS_THAN_OR_EQUAL",
  "BINARY_LESS_THAN",
  "BINARY_GREATER_THAN_OR_EQUAL",
  "BINARY_GREATER_THAN",
  "BINARY_BITWISE_AND",
  "BINARY_BITWISE_OR",
  "BINARY_BITWISE_XOR",
  "BINARY_LEFT_SHIFT",
  "BINARY_RIGHT_SHIFT",
  "DEFINE_FUNC"
};

struct Var
{
    string name;
    list<string> args;
    list<Token> val;
    bool functionLike;
};

const bool g_debug=false;
string g_mode;
string g_outstring;
FILE* g_outfile;
int g_lineno;
string g_fname;
bool g_hasIncludeSupported;

list<string> g_blacklist;
map<string, stack<Var>> g_stacks;
map<string, string> g_attributeMap;

void processFile(string fname, map<string,Var>& vars, const list<string>& includePaths, list<string>& included);

#include <vitasdk.h>
#include "../debug_utils.h"

void wrtError(string msg)
{
	vgl_log("GLSL Preprocessor: ERROR: line %s: %s\n", to_string(g_lineno).c_str(), msg.c_str());
    throw "ERROR, line " + to_string(g_lineno) + ", " + g_fname + ": " + msg;
}

void replace(list<Token> &mylist, list<Token>::iterator st, list<Token>::iterator ed, list<Token> replacement)
{
    mylist.erase(st, ed);

    if (ed == mylist.end())
    {
        for (Token tok : replacement)
            mylist.push_back(tok);
    }
    else
    {
        for (Token tok : replacement)
            mylist.insert(ed, tok);
    }
}

void replace(list<Token>& mylist, list<Token>::iterator st, list<Token>::iterator ed, Token replacement)
{
    mylist.erase(st, ed);

    if (ed == mylist.end())
    {
        mylist.push_back(replacement);
    }
    else
    {
        mylist.insert(ed, replacement);
    }
}

bool incomment = false;

Token getTok(char* st, char** ed, bool *skipped)
{
    int i, j;
    Token tok;
    *skipped = false;

    while (true)
    {
        bool done = false;

        if (*st == '/' && *(st + 1) == '*')
        {
            incomment = true;
            st += 2;
        }

        while (incomment)
        {
            if (*st == '\0')
            {
                tok.type = -1;
                return tok;
            }
            if (*st == '*' && *(st + 1) == '/')
            {
                incomment = false;
                st += 2;
                break;
            }
            st++;
            done = true;
        }

        while (isspace(*st))
        {
            *skipped = true;
            st++;
            done = true;
        }
        if (!done) break;
    }

    if (*st == '\0')
    {
        tok.type = -1;
        return tok;
    }

    if (*st == '/' && *(st + 1) == '/')
    {
        tok.type = -1;
        return tok;
    }

    int numToks = sizeof(tokNames) / sizeof(char*);

    for (j = 0; j < numToks; j++)
    {
        size_t lentok = strlen(tokNames[j]);
        int puncTok = j < DEFINE;
        bool good = true;
        for (i = 0; i < lentok; i++)
        {
            if (*(st + i) != tokNames[j][i])
            {
                good = false;
                break;
            }
        }
        if (good && (puncTok || !(isalnum(*(st + lentok)) || *(st + lentok) == '_')))
        {
            *ed = st + lentok;
            tok.type = j;
            return tok;
        }
    }

    if (*st == '#')
    {
        *ed = st + 1;
        tok.type = HASH;
        return tok;
    }

    if (*st == 'L' && *(st + 1) == '"')
    {
        st += 2;
        char* p = st;
        while (*p != '\0')
        {
            if (*p == '"' && !(*(p - 1) == '\\' && *(p - 2) != '\\'))
            {
                size_t sz = p - st;
                tok.id = string(st, sz);
                tok.type = WSTRING;
                *ed = p + 1;
                return tok;
            }
            p++;
        }
        wrtError("Unexpected EOF while scanning string const");
    }
    else if (*st == 'L' && *(st + 1) == '\'')
    {
        st += 2;
        char* p = st;
        while (*p != '\0')
        {
            if (*p == '\'' && !(*(p - 1) == '\\' && *(p - 2) != '\\'))
            {
                size_t sz = p - st;
                tok.id = string(st, sz);
                tok.type = WCHAR;
                *ed = p + 1;
                return tok;
            }
            p++;
        }
        wrtError("Unexpected EOF while scanning char const");
    }
    else if (*st == '"')
    {
        st++;
        char* p = st;
        while (*p != '\0')
        {
            if (*p == '"' && !(*(p - 1) == '\\' && *(p - 2) != '\\'))
            {
                size_t sz = p - st;
                tok.id = string(st, sz);
                tok.type = STRING;
                *ed = p + 1;
                return tok;
            }
            p++;
        }
        wrtError("Unexpected EOF while scanning string const");
    }
    else if (*st == '\'')
    {
        st++;
        char* p = st;
        while (*p != '\0')
        {
            if (*p == '\'' && !(*(p - 1) == '\\' && *(p - 2) != '\\'))
            {
                size_t sz = p - st;
                tok.id = string(st, sz);
                tok.type = CHAR;
                *ed = p + 1;
                return tok;
            }
            p++;
        }
        wrtError("Unexpected EOF while scanning char const");
    }
    else if (isalpha(*st) || *st == '_' || *st == '$')
    {

        char* p = st;

        while (isalnum(*p) || *p == '_' || *p == '$')
        {
            p++;
        }
        *ed = p;
        tok.type = IDENTIFIER;
        size_t sz = *ed - st;
        tok.id = string(st, sz);
        return tok;
    }
    else if (isdigit(*st))
    {

        char* p = st;

        char prev=' ';
        while (isalnum(*p) || *p == '.' || *p=='\'' || (prev=='E' && (*p == '+' || *p == '-')))
        {
            prev = toupper(*p);
            p++;
        }
        *ed = p;
        tok.type = NUMBER;
        size_t sz = *ed - st;
        tok.id = string(st, sz);
        return tok;
    }
    else
    {
        throw string("Error could not parse token, ") + st + " (line " + to_string(g_lineno) + ", file " + g_fname + ")";
    }

	return tok;
}

list<Token> getTokLine(char* buff)
{
    char* st = buff;
    char* ed;

    for (st = buff; *st != '\0'; st++)
    {
        if (*st == '#')
        {
            char* p = st;
            p++;
            bool foundSpace = false;
            while (isspace(*p))
            {
                foundSpace = true;
                p++;
            }
            if (foundSpace)
            {
                *st = ' ';
                *(p - 1) = '#';
            }
            break;
        }
        else if (!isspace(*st))
            break;
    }

    st = buff;
    list<Token> line;

    bool skipped;
    while (true)
    {
        Token tok = getTok(st, &ed, &skipped);
        if (tok.type == -1) break;
        line.push_back(tok);
        st = ed;
        if (line.size() == 3 && line.begin()->type == DEFINE && tok.type == OPEN_BRACKET && !skipped)
            line.begin()->type = DEFINE_FUNC;
    }

    return line;
}

void writeTok(Token tok)
{
    if (tok.type == IDENTIFIER || tok.type==NUMBER)
    {
        fprintf(g_outfile, "%s", tok.id.c_str());
    }
    else if (tok.type == STRING)
    {
        fprintf(g_outfile, "\"%s\"", tok.id.c_str());
    }
    else if (tok.type == CHAR)
    {
        fprintf(g_outfile, "'%s'", tok.id.c_str());
    }
    else if (tok.type == WSTRING)
    {
        fprintf(g_outfile, "L\"%s\"", tok.id.c_str());
    }
    else if (tok.type == WCHAR)
    {
        fprintf(g_outfile, "L'%s'", tok.id.c_str());
    }
    else if (tok.type == HASH)
    {
        fprintf(g_outfile, "#");
    }
    else if (tok.type == DEFINE_FUNC)
    {
        fprintf(g_outfile, "#define");
    }
    else
    {
        fprintf(g_outfile, "%s", tokNames[tok.type]);
    }
}

string tok2Str(Token tok)
{
    if (tok.type == IDENTIFIER || tok.type == NUMBER)
    {
        return tok.id;
    }
    else if (tok.type == STRING)
    {
        return "\"" + tok.id + "\"";
    }
    else if (tok.type == CHAR)
    {
        return "'" + tok.id + "'";
    }
    else if (tok.type == WSTRING)
    {
        return "L\"" + tok.id + "\"";
    }
    else if (tok.type == WCHAR)
    {
        return "L'" + tok.id + "'";
    }
    else if (tok.type == HASH)
    {
        return "#";
    }
    else if (tok.type == DEFINE_FUNC)
    {
        return "#define";
    }
    else
    {
        return tokNames[tok.type];
    }
}

string tok2StrArgs(Token tok, list<Token> stringActuals, list<string> args)
{
    bool found = false;
    string str;
    if (tok.type == IDENTIFIER)
    {
        auto itStringActuals = stringActuals.begin();
        for (string arg : args)
        {
            if (tok.id == arg)
            {
                str = itStringActuals->id;
                found = true;
                break;
            }
            itStringActuals++;
        }
    }
    if (!found)
    {
        str = tok2Str(tok);
    }
    return str;
}

void writeLine(list<Token> line)
{

    string str = "";

    if (line.empty())
    {
    }
    else if (line.front().type == DEFINE_FUNC)
    {
        auto it = line.begin();

        str += "#define ";
        it++;

        str += tok2Str(*it);
        it++;

        str += tok2Str(*it);
        it++;

        for (; it != line.end(); it++)
        {
            str += (" " + tok2Str(*it));
        }
    }
    else
    {
        Token prev;
        prev.type = -1;
        for (Token tok : line)
        {
            if (!(tok.type < 52)) {
                if (prev.type != -1 && (!(prev.type < 52)))
                    str += " ";
            }

            str += tok2Str(tok);
            prev = tok;
        }
    }
    str += '\n';

    if (g_outfile == NULL)
    {
        g_outstring += str;
    }
    else
    {
        fprintf(g_outfile, "%s", str.c_str());
    }

}

bool expand(list<Token>& line, map<string,Var>& vars, set<string> used)
{
    set<string> used2;
    auto it_tok = line.begin();
    while (it_tok != line.end())
    {
        used2 = used;

        Token tok = *it_tok;

        bool found = false;

        if (tok.type == IDENTIFIER && used.count(tok.id)==0)
        {

            list<Token> lineReplace;
            Var varToReplace;

            auto pvar = vars.find(tok.id);
            if (pvar != vars.end())
            {
                varToReplace = pvar->second;
                lineReplace = varToReplace.val;
                found = true;
            }

            if (found)
            {
                auto st = it_tok;
                auto ed = it_tok;
                ed++;

                bool functionLikeExpanded = false;
                if (varToReplace.functionLike && ed != line.end() && ed->type == OPEN_BRACKET)
                {

                    list<list<Token>> actuals;
                    list<Token> actual;
                    ed++;
                    if (ed == line.end()) return false;

                    if (ed->type == CLOSE_BRACKET)
                    {
                        ed++;
                    }
                    else
                    {
                        int level = 0;
                        bool vararg = (varToReplace.args.back() == "__VA_ARGS__");
                        size_t nargs = varToReplace.args.size();
                        int iarg = 0;

                        while (!(ed->type == CLOSE_BRACKET && level == 0))
                        {
                            if (ed->type == OPEN_BRACKET) level++;
                            if (ed->type == CLOSE_BRACKET) level--;

                            if (ed->type == COMMA && level == 0 && !(vararg && iarg == nargs - 1))
                            {
                                actuals.push_back(actual);
                                actual.clear();
                                iarg++;
                            }
                            else
                            {
                                actual.push_back(*ed);
                            }
                            ed++;
                            if (ed == line.end()) return false;
                        }
                        actuals.push_back(actual);
                        ed++;
                    }

                    if (actuals.size() != varToReplace.args.size())
                    {
                        wrtError("Error: wrong number of arguments for function-like macro invocation");
                    }

                    list<list<Token>> expandedActuals;
                    for (auto actual : actuals)
                    {
                        expandedActuals.push_back(actual);
                    }

                    for (auto& expandedActual : expandedActuals)
                        expand(expandedActual, vars, used2);

                    list<Token> stringActuals;
                    for (auto actual : actuals)
                    {
                        string str;
                        Token prev; prev.type = -1;
                        for (Token tok : actual)
                        {
                            if (prev.type != -1)
                                str += " ";
                            str += tok2Str(tok);
                            prev = tok;
                        }
                        Token tok;
                        tok.type = STRING;
                        tok.id = str;
                        stringActuals.push_back(tok);
                    }

                    auto it = lineReplace.begin();
                    while (it != lineReplace.end())
                    {
                        auto it1 = next(it);
                        if (it1 != lineReplace.end() && it1->type == HASH2)
                        {

                            string str = tok2StrArgs(*it, stringActuals, varToReplace.args);
                            do
                            {
                                it1++;
                                if (it1 == lineReplace.end()) wrtError("## cannot be at end of line");
                                str += tok2StrArgs(*it1, stringActuals, varToReplace.args);
                                it1++;
                            } while (it1 != lineReplace.end() && it1->type == HASH2);

                            char* ed;
                            bool skipped;
                            Token tok = getTok(const_cast<char*>(str.c_str()), &ed, &skipped);
                            replace(lineReplace, it, it1, tok);
                        }
                        else if (it->type == IDENTIFIER)
                        {
                            auto itExpandedActuals = expandedActuals.begin();
                            for (auto arg : varToReplace.args)
                            {
                                if (it->id == arg)
                                {
                                    replace(lineReplace, it, it1, *itExpandedActuals);
                                    break;
                                }
                                itExpandedActuals++;
                            }
                        }
                        else if (it->type == HASH)
                        {
                            if (it1->type != IDENTIFIER) wrtError("# must be followed by variable");

                            string name = it1->id;
                            it1++;
                            auto itStringActuals = stringActuals.begin();
                            bool found = false;
                            for (auto arg : varToReplace.args)
                            {
                                if (name == arg)
                                {
                                    replace(lineReplace, it, it1, *itStringActuals);
                                    found = true;
                                    break;
                                }
                                itStringActuals++;
                            }
                            if (!found) wrtError("# must be followed by argument");
                        }
                        it = it1;
                    }
                    functionLikeExpanded = true;
                }

                if (!(varToReplace.functionLike && !functionLikeExpanded))
                {
                    used2.insert(varToReplace.name);
                    expand(lineReplace, vars, used2);
                    replace(line, st, ed, lineReplace);
                }
                it_tok = ed;

                if (ed!=line.end() && ed->type == OPEN_BRACKET)
                {
                    auto prev = ed;
                    prev--;
                    if (prev->type == IDENTIFIER)
                    {
                        auto p=vars.find(prev->id);
                        if (p != vars.end() && p->second.functionLike) it_tok = prev;
                    }
                }
            }
        }
        if (!found) it_tok++;
    }
    return true;
}

string findIncludeFile(string file, string include, const list<string>& includePaths, bool quoted)
{
    if (quoted)
    {

        string base = "";
        for (int i = file.length(); i >= 0; i--)
        {
            if (file[i] == '/')
            {
                base = file.substr(0, i + 1);
                break;
            }
        }

        string relPath = base + include;
        FILE* fp = fopen(relPath.c_str(), "r");
        if (fp != NULL)
        {
            fclose(fp);
            return relPath;
        }
    }

    for (string path : includePaths)
    {
        string fname = path + include;
        FILE* fp = fopen(fname.c_str(), "r");
        if (fp != NULL)
        {
            fclose(fp);
            return fname;
        }
    }

    throw "Could not open include file " + include;
}

void expandIfFuncs(list<Token>& line, map<string, Var>& vars, const list<string>& includePaths)
{
    Token tok;
    tok.type = NUMBER;

    for (auto it = line.begin(); it != line.end();)
    {
        if (it->type == IDENTIFIER && it->id == "defined")
        {
            auto ed = it;
            ed++;

            if (ed == line.end())
            {
                wrtError("unexpected end of line when processing defined");
            }

            string name;
            if (ed->type == IDENTIFIER || ed->type==NOEXPAND)
            {
                name = ed->id;
                ed++;
            }
            else if (ed->type == OPEN_BRACKET)
            {
                ed++;
                if (ed->type != IDENTIFIER && ed->type!=NOEXPAND) wrtError("defined bad, expecting identifier");
                name = ed->id;
                ed++;
                if (ed->type != CLOSE_BRACKET) wrtError("expected ) on defined");
                ed++;
            }
            else
                wrtError("defined must specify a macro");

            tok.id = "0";

            if ((name == "__has_cpp_attribute" && !g_attributeMap.empty()) || (name == "__has_include" && g_hasIncludeSupported) || vars.count(name) > 0)
            {
                tok.id = "1";
            }

            replace(line, it, ed, tok);
            it = ed;
        }
        else if (it->type == IDENTIFIER && it->id == "__has_include" && g_hasIncludeSupported)
        {
            auto ed = it;
            ed++;

            if (ed == line.end() || ed->type != OPEN_BRACKET)
            {
                wrtError("Malformed __has_include");
            }
            ed++;

            if (ed->type != LESSTHAN)
            {
                throw string("Weird __has_include, expected <");
            }
            ed++;

            string include;
            while (ed->type != GREATERTHAN)
            {
                include += tok2Str(*ed);
                ed++;
            }
            ed++;

            if (ed->type != CLOSE_BRACKET)
                throw string("Weird __has_include, expected )");
            ed++;

            tok.id = "1";
            try
            {
                findIncludeFile("", include, includePaths, false);
            }
            catch (string)
            {
                tok.id = "0";
            }

            replace(line, it, ed, tok);
            it = ed;
        }
        else if (it->type == IDENTIFIER && it->id == "__has_cpp_attribute" && !g_attributeMap.empty())
        {
            auto ed = it;
            ed++;

            if (ed == line.end() || ed->type != OPEN_BRACKET)
            {
                wrtError("Malformed __has_cpp_attribute");
            }
            ed++;

            if (ed == line.end() || ed->type != IDENTIFIER)
            {
                wrtError("Malformed __has_cpp_attribute, expected identifier");
            }
            string id = ed->id;
            ed++;

            if (ed == line.end() || ed->type != CLOSE_BRACKET)
            {
                wrtError("Malformed __has_cpp_attribute, expected )");
            }
            ed++;

            tok.id = "0";
            if (g_attributeMap.find(id) != g_attributeMap.end())
                tok.id = g_attributeMap[id];

            replace(line, it, ed, tok);
            it = ed;
        }
        else
            it++;
    }

}

void expandIf(list<Token>& line, map<string,Var>& vars, const list<string>& includePaths)
{
    expandIfFuncs(line, vars, includePaths);
    expand(line, vars, set<string>());
    expandIfFuncs(line, vars, includePaths);

    for (Token& tok : line)
    {
        if (tok.type == IDENTIFIER)
        {
            tok.type = NUMBER;
            tok.id = "0";
        }
    }
}

bool mismatched(list<Token> &line, map<string,Var> &vars)
{
    if (line.empty()) return false;

    auto it = line.begin();
    while (it != line.end())
    {
        auto it2 = it;
        it2++;

        if (it2 == line.end()) break;

        if (it2->type == OPEN_BRACKET && it->type == IDENTIFIER && vars.count(it->id) > 0 && vars[it->id].functionLike)
        {
            it2++;
            if (it2 == line.end()) return true;

            int level = 0;
            while (!(it2->type == CLOSE_BRACKET && level==0))
            {
                if (it2->type == OPEN_BRACKET) level++;
                if (it2->type == CLOSE_BRACKET) level--;
                it2++;
                if (it2 == line.end()) return true;
            }
            it2++;
        }
        it = it2;
    }
    return false;
}

void setLineFile(int lineno, string fname, map<string, Var>& vars)
{
    vars["__FILE__"].val.front().id = fname;
    vars["__LINE__"].val.front().id = to_string(lineno);

    g_lineno = lineno;
    g_fname = fname;
}

void preventDefinedExpand(list<Token> &val)
{
    for (auto it = val.begin(); it != val.end(); it++)
    {
        if (it->type == IDENTIFIER && it->id == "defined")
        {
            auto it2 = it;
            it2++;
            if (it2 == val.end()) return;
            if (it2->type == IDENTIFIER)
            {
                it2->type = NOEXPAND;
            }
            it2++;
            if (it2 == val.end()) return;
            if (it2->type == IDENTIFIER)
            {
                it2->type = NOEXPAND;
            }
        }
    }
}

void processLine(list<list<Token>>::iterator &it_line, map<string,Var> &vars, const list<string> &includePaths, list<string> &included, string fname, int &lineno, bool wrt)
{
    list<Token> line = *it_line;
    setLineFile(lineno, fname, vars);

    if (line.size() == 0)
    {
        it_line++;
        lineno++;
        return;
    }

    int ind = 0;
    for (Token tok : line)
    {
        if (ind > 0 && tok.type >= DEFINE && tok.type <= PRAGMA)
        {
            wrtError("Preprocessor directive must be first token in line");
        }
        ind++;
    }

    int type = line.front().type;
    if (type == ENDIF || type == ELSE || type == ELIF)
    {
        wrtError("Malformed if block");
    }

    if (type == ERROR)
    {
        if (wrt)
        {
            string err;
            for (Token tok : line)
            {
                err += tok2Str(tok);
            }
            wrtError("Preprocessor terminated with #error: " + err);
        }
        it_line++;
        lineno++;
    }

    else if (type == WARNING)
    {
        if (wrt)
        {
            string warn;
            for (Token tok : line)
            {
                warn += tok2Str(tok);
            }
            printf("Preprocessor WARNING: %s\n", warn.c_str());
        }
        it_line++;
        lineno++;
    }

    else if (type == PRAGMA)
    {
        if (wrt)
        {
            auto it = line.begin();
            it++;
            if (it->type == IDENTIFIER && it->id == "once")
            {
                g_blacklist.push_back(fname);
                if (g_mode=="full" || g_mode=="flatten") writeLine(line);
            }
            else if (it->type == IDENTIFIER && it->id == "push_macro")
            {
                it++;
                if (it->type != OPEN_BRACKET) wrtError("Expected (");

                it++;
                if (it->type != STRING) wrtError("Expected string");
                string name = it->id;

                it++;
                if (it->type != CLOSE_BRACKET) wrtError("Expected )");

                if (vars.count(name) > 0)
                    g_stacks[name].push(vars[name]);

                if (g_mode == "flatten") writeLine(line);
            }
            else if (it->type == IDENTIFIER && it->id == "pop_macro")
            {
                it++;
                if (it->type != OPEN_BRACKET) wrtError("Expected (");

                it++;
                if (it->type != STRING) wrtError("Expected string");
                string name = it->id;

                it++;
                if (it->type != CLOSE_BRACKET) wrtError("Expected )");

                auto pstack = g_stacks.find(name);

                if (pstack == g_stacks.end())
                {
                    auto pvar = vars.find(name);
                    if (pvar != vars.end()) vars.erase(pvar);
                }
                else
                {
                    vars[name] = g_stacks[name].top();
                    g_stacks[name].pop();
                }
                if (g_mode == "flatten") writeLine(line);
            }
            else
            {
                if (g_mode=="full") expand(line, vars, set<string>());
                if (g_mode == "full" || g_mode == "flatten") writeLine(line);
            }
        }
        it_line++;
        lineno++;
    }

    else if (type == LINE)
    {
        auto it = line.begin();
        it++;
        if (it->type == NUMBER)
        {
            char* endptr = NULL;
            errno = 0;

            lineno = strtol(it->id.c_str(), &endptr, 0);
            setLineFile(lineno, fname, vars);

            if (!(errno == 0 && *endptr == '\0'))
            {
                wrtError("Error: failed to make sense of number. Integers must be used in #line statements: " + it->id);
            }
        }
        it_line++;
        lineno++;
    }

    else if (type == INCLUDE)
    {
        if (wrt)
        {
            auto it = line.begin();
            it++;

            if (it->type != LESSTHAN && it->type != STRING)
            {
                expand(line, vars, set<string>());
                it = line.begin();
                it++;
            }

            string includeFile;
            if (it->type == STRING)
            {
                includeFile=findIncludeFile(fname, it->id, includePaths, true);
            }
            else
            {
                if (it->type != LESSTHAN)
                {
                    wrtError("Weird INCLUDE, expected <");
                }
                it++;

                string include;
                while (it != line.end() && it->type != GREATERTHAN)
                {
                    Token tok = *it;
                    if (tok.type == STRING || tok.type == CHAR)
                    {
                        wrtError("Weird Include: string or char literal found in <filename>");
                    }

                    if (tok.type == IDENTIFIER || tok.type == NUMBER)
                    {
                        include += tok.id;
                    }
                    else
                    {
                        include += tokNames[tok.type];
                    }
                    it++;
                }
                includeFile = findIncludeFile(fname, include, includePaths, false);
            }

            if (find(g_blacklist.begin(), g_blacklist.end(), includeFile) == g_blacklist.end())
            {
                processFile(includeFile, vars, includePaths, included);
                if (g_debug) fprintf(g_outfile, "# %d \"%s\" 2\n", g_lineno, fname.c_str());
            }

            if (find(included.begin(), included.end(), includeFile) == included.end()) included.push_back(includeFile);
        }
        it_line++;
        lineno++;
    }

    else if (type == DEFINE)
    {
        if (wrt)
        {
            auto it = line.begin();
            it++;

            Var var;
            var.name = it->id;
            var.functionLike = false;
            it++;

            if (it != line.end())
            {
                var.val = list<Token>(it, line.end());
            }

            preventDefinedExpand(var.val);

            if (vars.count(var.name) > 0)
            {
                printf("Warning: redefining macro %s\n", var.name.c_str());
            }

            vars[var.name] = var;

            if (g_mode == "flatten") writeLine(line);
        }

        it_line++;
        lineno++;
    }

    else if (type == DEFINE_FUNC)
    {
        if (wrt)
        {
            auto it = line.begin();
            it++;

            Var var;
            var.name = it->id;
            var.functionLike = true;
            it++;

            if (it == line.end() || it->type != OPEN_BRACKET) wrtError("Expected (");

            it++;
            while (it->type != CLOSE_BRACKET)
            {
                if (it->type == DOT3)
                    var.args.push_back("__VA_ARGS__");
                else if (it->type == IDENTIFIER)
                    var.args.push_back(it->id);
                else if (it->type != COMMA)
                    wrtError("Error in arg list");
                it++;
            }
            it++;

            int ind = 0;
            for (string arg : var.args)
            {
                if (ind < var.args.size() - 1 && arg == "__VA_ARGS__") wrtError("... must be last argument");
                ind++;
            }

            var.val = list<Token>(it, line.end());
            preventDefinedExpand(var.val);

            if (vars.count(var.name)>0)
                printf("Warning: redefining macro %s\n", var.name.c_str());

            vars[var.name] = var;

            if (g_mode == "flatten")
            {
                writeLine(line);
            }

        }

        it_line++;
        lineno++;
    }

    else if (type == UNDEF)
    {
        if (wrt)
        {
            auto itname = line.begin();
            itname++;
            string name = itname->id;

            auto pvar = vars.find(name);
            if (pvar == vars.end())
            {
                printf("Warning: #undef used but macro not defined: %s\n", name.c_str());
            }
            else
            {
                vars.erase(pvar);
            }
            if (g_mode == "flatten") writeLine(line);
        }

        it_line++;
        lineno++;
    }

    else if (type == IF || type == IFDEF || type == IFNDEF)
    {
        bool shouldWrt;
        bool done = false;

        if (type == IF)
        {
            expandIf(line, vars, includePaths);
            if (expression::evaluate(line, fname, lineno))
            {
                shouldWrt = true;
                done = true;
            }
            else
            {
                shouldWrt = false;
            }
        }
        else if (type == IFDEF || type == IFNDEF)
        {
            auto it = line.begin();
            it++;

            string name = it->id;
            bool found = (name=="__has_include" && g_hasIncludeSupported) || (name=="__has_cpp_attribute" && !g_attributeMap.empty()) || vars.count(name) > 0;

            if (type == IFDEF && found)
            {
                shouldWrt = true;
                done = true;
            }
            else if (type==IFNDEF && !found)
            {
                shouldWrt = true;
                done = true;
            }
            else
            {
                shouldWrt = false;
            }
        }

        it_line++;
        lineno++;

        while (it_line->size()==0 || it_line->front().type != ENDIF)
        {
            setLineFile(lineno, fname, vars);

            if (it_line->size() == 0)
            {
                it_line++;
                lineno++;
            }
            else if ((*it_line).front().type == ELSE)
            {
                it_line++;
                lineno++;
                if (!done)
                    shouldWrt = true;
                else
                    shouldWrt = false;
            }
            else if ((*it_line).front().type == ELIF)
            {
                list<Token> line2;
                if (!done)
                {
                    line2 = *it_line;
                    expandIf(line2, vars, includePaths);
                }

                if (!done && expression::evaluate(line2, fname, lineno))
                {
                    shouldWrt = true;
                    done = true;
                }
                else
                    shouldWrt = false;

                it_line++;
                lineno++;
            }
            else
                processLine(it_line, vars, includePaths, included, fname, lineno, wrt && shouldWrt);
        }
        it_line++;
        lineno++;
    }
    else
    {
        if (wrt)
        {
            if (g_mode == "full")
            {
                while (true)
                {
                    if (expand(line, vars, set<string>())) break;
                    while (mismatched(line, vars))
                    {
                        it_line++;
                        lineno++;
                        list<Token> line2 = *it_line;
                        for (Token tok : line2)
                        {
                            line.push_back(tok);
                        }
                    }
                }

                writeLine(line);
            }
            else if (g_mode == "flatten")
            {
                writeLine(line);
            }

            if (fname.rfind(".rc") == fname.size() - 3 && line.size() >= 3)
            {
                auto it = line.begin();
                it++;
                string id = it->id;
                if (it->type == IDENTIFIER && (id == "ICON" || id == "BITMAP" || id == "CURSOR" || id == "FONT" || id == "MESSAGETABLE"))
                {
                    it++;
                    if (it->type == STRING)
                    {
                        try
                        {
                            string file = findIncludeFile(fname, it->id, includePaths, true);
                            included.push_back(file);
                        }
                        catch (string) {}
                    }
                }
            }
        }

        it_line++;
        lineno++;
    }
}

void processFile(string fname, map<string,Var> &vars, const list<string> &includePaths, list<string> &included)
{

    char* source = (char *)fname.c_str();

    if (g_debug)
    {
        printf("###%s###\n", source);
        printf("source length=%llu\n", strlen(source));
    }

    incomment = false;
    char* st = source;
    bool done = false;
    g_lineno = 1;
    list<list<Token> > lines;

    g_fname = fname;
    while (!done)
    {
        char* ed = st;
        int extra = 0;
        while (*ed != '\r' && *ed != '\n' && *ed != '\0')
        {
            if (*ed == '\\' && *(ed + 1) == '\n')
            {
                *ed = ' ';
                *(ed + 1) = ' ';
                extra++;
            }
            else if (*ed == '\\' && *(ed + 1) == '\r' && *(ed + 2) == '\n')
            {
                *ed = ' ';
                *(ed + 1) = ' ';
                *(ed + 2) = ' ';
                extra++;
            }
            ed++;
        }

        int skip;
        if (*ed == '\0')
            done = true;
        else if (*ed == '\r' && *(ed + 1) == '\n')
            skip = 2;
        else if (*ed == '\n')
            skip = 1;

        *ed = '\0';

        lines.push_back(getTokLine(st));
        g_lineno++;

        for (int i = 0; i < extra; i++)
        {
            lines.push_back(list<Token>());
            g_lineno++;
        }

        if (!done) st = ed + skip;
    }

    if (incomment) wrtError("runaway multiline comment");

    if (g_mode=="lex")
    {
        for (auto line : lines)
        {
            writeLine(line);
        }
        return;
    }

    if (g_debug)
    {
        for (auto it_line = lines.begin(); it_line != lines.end(); it_line++)
        {
            list<Token> line = *it_line;

            for (auto it_tok = line.begin(); it_tok != line.end(); it_tok++)
            {
                Token tok = *it_tok;
                printf("%s", names[tok.type]);

                if (tok.type == IDENTIFIER || tok.type == NUMBER || tok.type == STRING || tok.type == CHAR)
                    printf(": '%s'\n", tok.id.c_str());
                else
                    printf("\n");
            }
            printf("--------------------\n");
        }
    }

    int lineno = 1;
    auto it_line = lines.begin();
    while (it_line != lines.end())
    {
        processLine(it_line, vars, includePaths, included, fname, lineno, true);
    }
}

string preprocess(string mode, string infile, string outfile, list<string> defines, list<string> includePaths, list<string> forceIncludes,
    list<string> &included, map<string, string> attributeMap, bool hasIncludeSupported)
{

    if (mode != "full" && mode != "flatten" && mode != "dependencies" && mode!="lex")
    {
        throw string("Illegal preprocess mode: must be 'full', 'flatten', 'dependencies'");
    }

    g_mode = mode;
    g_attributeMap = attributeMap;
    g_hasIncludeSupported = hasIncludeSupported;

    tm* newTime;
    time_t szClock;

    time(&szClock);

    newTime = localtime(&szClock);

    map<string, Var> vars;

    Token tok;
    Var var;
    var.functionLike = false;

    tok.type = STRING;
    tok.id = "";
    var.name = "__FILE__";
    var.val.clear();
    var.val.push_back(tok);
    vars["__FILE__"] = var;

    tok.type = NUMBER;
    tok.id = "0";
    var.name = "__LINE__";
    var.val.clear();
    var.val.push_back(tok);
    vars["__LINE__"] = var;

    tok.type = STRING;
    tok.id = asctime(newTime);
    var.name = "__DATE__";
    var.val.clear();
    var.val.push_back(tok);
    vars["__DATE__"] = var;

    tok.type = STRING;
    tok.id = asctime(newTime);
    var.name = "__TIME__";
    var.val.clear();
    var.val.push_back(tok);
    vars["__TIME__"] = var;

    incomment = false;

    list<list<Token>> lines;
    for (string def : defines)
    {
        char* p = const_cast<char*>(def.c_str());
        list<Token> line = getTokLine(p);
        lines.push_back(line);
    }

    int lineno = 1;
    for (auto it = lines.begin(); it != lines.end();)
    {
        processLine(it, vars, includePaths, included, "", lineno, true);
    }

    for (string &incl : includePaths)
    {
        for (char& c : incl)
        {
            if (c == '\\') c = '/';
        }

        if (incl.back() != '/')
            incl += '/';
    }

    g_outfile = NULL;
    if (g_mode == "full" || g_mode == "flatten" || g_mode=="lex")
    {
        if (outfile == "stdout")
        {
            g_outfile = stdout;
        }
        else if (outfile == "")
        {
            g_outfile = NULL;
        }
        else
        {
            g_outfile = fopen(outfile.c_str(), "w");
        }
    }

    g_outstring.reserve(1024);
    g_outstring = "";

    lines.clear();
    incomment = false;
    for (string fi : forceIncludes)
    {
        char* p = const_cast<char*>(fi.c_str());
        list<Token> line = getTokLine(p);
        lines.push_back(line);
    }

    lineno = 1;
    for (auto it = lines.begin(); it != lines.end();)
    {
        processLine(it, vars, includePaths, included, infile, lineno, true);
    }

    processFile(infile, vars, includePaths, included);

    if (g_mode == "full" || g_mode == "flatten" || g_mode == "lex")
    {
        if (outfile != "stdout" && outfile != "")
        {
            fclose(g_outfile);
        }
    }

    if (g_debug)
    {
        printf("\nMacros defined:\n");
        for (pair<string,Var> varpair : vars)
        {
            Var var = varpair.second;

            printf("%s", var.name.c_str());
            size_t nargs = var.args.size();

            if (var.functionLike)
            {
                printf("(");
                int n = 0;
                for (string s : var.args)
                {
                    n++;
                    printf("%s%s", s.c_str(), n == nargs ? "" : ", ");
                }
                printf(")");
            }

            printf(" := ");

            writeLine(var.val);
        }
    }

    return g_outstring;
}
}

static std::string out;

extern "C" {
char *glsl_preprocessor_run(char *mode, const char *infile) {
	std::list<std::string> dummy;
	std::list<std::string> defines;
	defines.push_back("#define GL_ES 1");
	defines.push_back("#define VITAGL");
	std::map<std::string, std::string> hasCppAttributeMap;
	out = preprocessor::preprocess(mode, infile, "", defines, dummy, dummy, dummy, hasCppAttributeMap, false);
	return (char *)out.c_str();
}

void glsl_preprocessor_clean() {
	out.clear();
	out.shrink_to_fit();
}
}
