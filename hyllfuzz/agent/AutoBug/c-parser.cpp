/*
      _         _        ____              
     / \  _   _| |_ ___ | __ ) _   _  __ _ 
    / _ \| | | | __/ _ \|  _ \| | | |/ _` |
   / ___ \ |_| | || (_) | |_) | |_| | (_| |
  /_/   \_\__,_|\__\___/|____/ \__,_|\__, |
                                     |___/ 
  Gregory J. Duck
*/

#include "tree_sitter/api.h"

extern "C" TSLanguage *tree_sitter_c();

static TSParser *parser = nullptr;

struct TSNodeItr
{
    TSNode node;
    int i;
};

static inline TSNodeItr begin(const TSNode &node)
{
    TSNodeItr itr = {node, 0};
    return itr;
}
static inline TSNodeItr end(const TSNode &node)
{
    TSNodeItr itr = {node, (int)ts_node_child_count(node)};
    return itr;
}
static inline TSNodeItr &operator++(TSNodeItr &itr)
{
    itr.i++;
    int max = ts_node_child_count(itr.node);
    if (itr.i >= max)
        itr.i = max;
    return itr;
}
static inline TSNodeItr &operator--(TSNodeItr &itr)
{
    itr.i--;
    if (itr.i < 0)
        itr.i = 0;
    return itr;
}
static inline TSNodeItr &operator+=(TSNodeItr &itr, int i)
{
    itr.i += i;
    int max = ts_node_child_count(itr.node);
    if (itr.i >= max)
        itr.i = max;
    return itr;
}
static inline TSNodeItr &operator-=(TSNodeItr &itr, int i)
{
    itr.i -= i;
    if (itr.i < 0)
        itr.i = 0;
    return itr;
}
static inline TSNode operator*(TSNodeItr &itr)
{
    return ts_node_child(itr.node, itr.i);
}
static inline bool operator==(const TSNodeItr &itr1, const TSNodeItr &itr2)
{
    return (itr1.i == itr2.i && ts_node_eq(itr1.node, itr2.node));
}
static inline bool operator!=(const TSNodeItr &itr1, const TSNodeItr &itr2)
{
    return !(itr1 == itr2);
}
static inline bool operator==(const TSNode &node, std::nullptr_t null)
{
    return ts_node_is_null(node);
}
static inline bool operator==(const TSNode &node, const char *type)
{
    return (strcmp(ts_node_type(node), type) == 0);
}
static inline bool operator!=(const TSNode &node, const char *type)
{
    return !(node == type);
}
static inline bool operator!=(const TSNode &node, std::nullptr_t null)
{
    return !(node == null);
}
static inline uint32_t lo(const TSNode &node)
{
    return ts_node_start_byte(node);
}
static inline uint32_t hi(const TSNode &node)
{
    return ts_node_end_byte(node);
}
static inline TSNode get(const TSNode &node, const char *field)
{
    return ts_node_child_by_field_name(node, field, strlen(field));
}
static inline TSNode get(const TSNode &node, unsigned i)
{
    return ts_node_child(node, i);
}
static TSNodeItr after(const TSNode &node, const char *type)
{
    auto i = begin(node), iend = end(node);
    for (; i != iend && *i != type; ++i)
            ;
    ++i;
    return i;
}
static std::string str(const TSNode &node)
{
    std::string s;
    char *str = ts_node_string(node);
    s += str;
    free(str);
    return s;
}

static Chunk parseChunk(const File &file, TSNode node, int kind)
{
    if (node == nullptr)
        return Chunk();
    return Chunk(file, lo(node), hi(node), kind);
}

static void parseParam(const File &file, TSNode param, Decl &decl)
{
    for (auto child: param)
    {
        if (child == "identifier")
        {
            Chunk x(file, lo(child), hi(child), NAME);
            NodePtr e(new Empty(file, x.hi));
//            debug("%sPARAM%s %s\n", RED, OFF, x.str().c_str());
            decl.insertVar(x, e);
        }
        else if (child == "type_identifier")
        {
            Chunk t = Chunk(file, lo(child), hi(child), NAME);
            decl.insertType(t);
        }
        else if (param == "array_declarator" && child == "[")
            break;
        else
            parseParam(file, child, decl);
    }
}

static Chunk parseFuncDecl(const File &file, TSNode node,
    std::vector<NodePtr> &Ps)
{
    if (node == nullptr)
        return Chunk();
    else if (node == "identifier")
        return Chunk(file, lo(node), hi(node), NAME);
    else if (node == "function_declarator")
    {
        Chunk f = parseFuncDecl(file, get(node, "declarator"), Ps);
        TSNode params = get(node, "parameters");
        if (params == nullptr)
            return f;
        for (auto child: params)
        {
            if (child == "parameter_declaration")
            {
                NodePtr node(new Decl(file, lo(child), hi(child)));
                Decl &decl = dynamic_cast<Decl &>(*node);
                parseParam(file, child, decl);
                if (decl.size() > 0)
                    Ps.push_back(std::move(node));
            }
        }
        return f;
    }
    else if (node == "attributed_declarator")
        return parseFuncDecl(file, get(node, (unsigned)0), Ps);
    else
        return parseFuncDecl(file, get(node, "declarator"), Ps);
}

static Chunk parseIdentifier(const File &file, TSNode node)
{
//    debug("parseIdent(%s%s%s)\n", YELLOW, str(node).c_str(), OFF);

    Chunk x;
    if (node == "identifier")
    {
        x = Chunk(file, lo(node), hi(node), NAME);
        return x;
    }
    for (auto child: node)
    {
        x = parseIdentifier(file, child);
        if (!x.empty())
            break;
    }
    return x;
}

static void parseLVal(const File &file, TSNode node, std::set<Chunk> &lvals)
{
    if (node == nullptr)
        return;
    Chunk x(file, lo(node), hi(node), NAME);
    if (node == "identifier")
        lvals.insert(x);
    else if (node == "subscript_expression")
        parseLVal(file, get(node, "argument"), lvals);
    else if (node == "field_expression")
        parseLVal(file, get(node, "argument"), lvals);
    else if (node == "pointer_expression")
        parseLVal(file, get(node, "argument"), lvals);
    else if (node == "parenthesized_expression")
    {
        auto i = after(node, "(");
        if (i != end(node))
            parseLVal(file, *i, lvals);
    }
}

static NodePtr parseExpr(const File &file, TSNode node, bool is_lval = false);
static void parseExpr(const File &file, TSNode node,
    std::set<Chunk> &names, std::set<Chunk> &types,
    std::set<Chunk> &fields, std::set<Chunk> &lvals,
    std::vector<NodePtr> &calls, bool is_lval = false)
{
    if (node == nullptr)
        return;
    Chunk x(file, lo(node), hi(node), NAME);
    if (node == "identifier")
        names.insert(x);
    else if (node == "type_identifier")
        types.insert(x);
    else if (node == "field_identifier")
        fields.insert(x);
    else if (node == "call_expression")
    {
        TSNode func = get(node, "function");
        Chunk f(file, lo(func), hi(func), NAME);
        parseExpr(file, func, names, types, fields, lvals, calls);
        TSNode args = get(node, "arguments");
        std::vector<NodePtr> argv;
        for (auto child: args)
        {
            if (child == "(" || child == ")" || child == "," || child == "...")
                continue;
            NodePtr arg = parseExpr(file, child, /*is_lval=*/true);
            if (arg != nullptr)
                argv.push_back(std::move(arg));
        }
        NodePtr call(new Call(file, lo(node), hi(node), f, argv));
//        debug("\t%sCALL%s [%s:%u] %s%s%s\n", YELLOW, OFF, file.path,
//        file.lineno(call->lo), CYAN, call->str().c_str(), OFF);
        calls.push_back(std::move(call));
        return;
    }
    else if (node == "assignment_expression")
        parseLVal(file, get(node, "left"), lvals);
    else if (node == "update_expression")
        parseLVal(file, get(node, "argument"), lvals);
    else if (is_lval && node == "pointer_expression" &&
                get(node, "operator") == "&")
        parseLVal(file, get(node, "argument"), lvals);
    for (auto child: node)
        parseExpr(file, child, names, types, fields, lvals, calls);
}

static NodePtr parseExpr(const File &file, TSNode node, bool is_lval)
{
    if (node == nullptr)
        return NodePtr(nullptr);
    std::set<Chunk> names, types, fields, lvals;
    std::vector<NodePtr> calls;
    parseExpr(file, node, names, types, fields, lvals, calls, is_lval);
    calls.shrink_to_fit();
    NodePtr e(new Expr(file, lo(node), hi(node), names, types, fields, lvals,
        calls));
    return e;
}

static void parseDecl(const File &file, TSNode node, Decl &decl)
{
//    debug("parseDecl(%s%s%s)\n", YELLOW, str(node).c_str(), OFF);
    if (node == nullptr)
        return;
    if (node == "identifier")
    {
        Chunk x = Chunk(file, lo(node), hi(node), NAME);
        NodePtr e(new Empty(file, hi(node)));
        decl.insertVar(x, e);
    }
    else if (node == "type_identifier")
    {
        Chunk t = Chunk(file, lo(node), hi(node), NAME);
        decl.insertType(t);
    }
    else if (node == "init_declarator")
    {
        Chunk x = parseIdentifier(file, get(node, "declarator"));
        if (x.empty())
            return;
        NodePtr e = parseExpr(file, get(node, "value"));
        decl.insertVar(x, e);
    }
    else if (node == "declaration_declarator")
    {
        Chunk x = parseIdentifier(file, get(node, "declarator"));
        if (x.empty())
            return;
        NodePtr e(new Empty(file, hi(node)));
        decl.insertVar(x, e);
    }
    else if (node == "function_declarator")
        parseDecl(file, get(node, "declarator"), decl);
    else
    {
        for (auto child: node)
            parseDecl(file, child, decl);
    }
}

static NodePtr parseForInit(const File &file, TSNode node)
{
    if (node == nullptr)
        return NodePtr(nullptr);
    DeclPtr decl(new Decl(file, lo(node), hi(node)));
    parseDecl(file, node, *decl);
    if (decl->size() != 0)
    {
        uint32_t ub = decl->lo;
        for (auto child: node)
        {
            if (child != ";")
                ub = std::max(ub, hi(child));
        }
        decl->hi = ub;
        return decl;
    }
    return parseExpr(file, node);
}

static NodePtr parseAST(const File &file, TSNode node)
{
    if (node == nullptr)
        return NodePtr(nullptr);
    else if (node == "comment")
        return NodePtr(new Comment(file, lo(node), hi(node)));
    else if (node == "compound_statement")
    {
        std::vector<NodePtr> elems;
        for (auto child: node)
        {
            NodePtr x = parseAST(file, child);
            if (x)
                elems.push_back(std::move(x));
        }
        return NodePtr(new Block(file, lo(node), hi(node), elems));
    }
    else if (node == "declaration")
    {
        DeclPtr decl(new Decl(file, lo(node), hi(node)));
        parseDecl(file, node, *decl);
//        debug("%sDECL%s %s%s%s ", GREEN, OFF, YELLOW, decl->str().c_str(), OFF);
//        for (auto &x: decl->vars)
//            debug("%s ", x.first.str().c_str());
//        debug("\n");
        return decl;
    }
    else if (node == "expression_statement")
    {
        return parseExpr(file, node);
    }
    else if (node == "if_statement")
    {
        NodePtr _cond = parseExpr(file, get(node, "condition"));
        NodePtr _then = parseAST(file, get(node, "consequence"));
        NodePtr _else = parseAST(file, get(node, "alternative"));
        if (_cond && _then)
        {
            if (_else)
                return NodePtr(new IfThenElse(file, lo(node), hi(node),
                    _cond, _then, _else));
            else
                return NodePtr(new IfThenElse(file, lo(node), hi(node),
                    _cond, _then));
        }
    }
    else if (node == "else_clause")
    {
        auto i = after(node, "else");
        if (i != end(node))
            return parseAST(file, *i);
    }
    else if (node == "switch_statement")
    {
        NodePtr _cond = parseExpr(file, get(node, "condition"));
        NodePtr _body = parseAST(file, get(node, "body"));
        if (_cond && _body)
            return NodePtr(new Switch(file, lo(node), hi(node),
                _cond, _body));
    }
    else if (node == "while_statement")
    {
        NodePtr _cond = parseExpr(file, get(node, "condition"));
        NodePtr _body = parseAST(file, get(node, "body"));
        if (_cond && _body)
            return NodePtr(new While(file, lo(node), hi(node),
                _cond, _body));
    }
    else if (node == "do_statement")
    {
        NodePtr _body = parseAST(file, get(node, "body"));
        NodePtr _cond = parseExpr(file, get(node, "condition"));
        if (_cond && _body)
            return NodePtr(new DoWhile(file, lo(node), hi(node),
                _body, _cond));
    }
    else if (node == "for_statement")
    {
        NodePtr _init = parseForInit(file, get(node, "initializer"));
        NodePtr _cond = parseExpr(file, get(node, "condition"));
        NodePtr _incr = parseExpr(file, get(node, "update"));
        NodePtr _body = parseAST(file, get(node, "body"));
        if (_body)
        {
            auto fixup = [] (NodePtr &next, NodePtr &node)
            {
                if (node == nullptr)
                    node = NodePtr(new Empty(next->file(), next->lo));
            };
            fixup(_body, _incr);
            fixup(_incr, _cond);
            fixup(_cond, _init);
            return NodePtr(new For(file, lo(node), hi(node),
                _init, _cond, _incr, _body));
        }
    }
    else if (node == "break_statement")
    {
        return NodePtr(new Break(file, lo(node), hi(node)));
    }
    else if (node == "continue_statement")
    {
        return NodePtr(new Continue(file, lo(node), hi(node)));
    }
    else if (node == "case_statement")
    {
        auto i = after(node, ":");
        if (i == end(node))
            return NodePtr(nullptr);
        std::vector<NodePtr> elems;
        for (auto child: node)
        {
            NodePtr x = parseAST(file, child);
            if (x)
                elems.push_back(std::move(x));
        }
        i = begin(node);
        if (*i == "default")
            return NodePtr(new Default(file, lo(node), hi(node), elems));
        else if (*i == "case")
        {
            ++i;
            NodePtr _cond = parseExpr(file, *i);
            if (_cond)
                return
                    NodePtr(new Case(file, lo(node), hi(node), _cond, elems));
        }
    }
    else if (node == "labeled_statement")
    {
        NodePtr _cond = parseExpr(file, get(node, "label"));
        auto i = after(node, ":");
        NodePtr _body = parseAST(file, *i);
        if (_cond && _body)
            return NodePtr(new Label(file, lo(node), hi(node), _cond, _body));
    }
    else if (node == "goto_statement")
    {
        NodePtr _labl = parseExpr(file, get(node, "label"));
        if (_labl)
            return NodePtr(new Goto(file, lo(node), hi(node), _labl));
    }
    else if (node == "return_statement")
    {
        auto i = after(node, "return");
        auto child = *i;
        if (child != nullptr && child != ";")
        {
            NodePtr _val = parseExpr(file, child);
            if (_val != nullptr)
                return NodePtr(new Return(file, lo(node), hi(node), _val));
        }
        else
            return NodePtr(new Return(file, lo(node), hi(node)));
    }
    else if (node == "preproc_if" || node == "preproc_ifdef")
    {
        std::vector<NodePtr> elems;
        for (auto child: node)
        {
            NodePtr x = parseAST(file, child);
            if (x)
                elems.push_back(std::move(x));
        }
        return NodePtr(new PreprocIf(file, lo(node), hi(node), elems));
    }
    else if (node == "{" || node == "}")
        ;
    else
    {
        warning("node type \"%s\" not handled", ts_node_type(node));
    }

    return NodePtr(nullptr);
}

static void initParser(void)
{
    if (parser != nullptr)
        return;
    parser = ts_parser_new();
    ts_parser_set_language(parser, tree_sitter_c());
}

static void parseFunc(const File &file, TSNode func)
{
    std::vector<NodePtr> Ps;
    Chunk name = parseFuncDecl(file, get(func, "declarator"), Ps);
    NodePtr body = parseAST(file, get(func, "body"));
    if (body == nullptr)
        body = NodePtr(new Empty(file, hi(func)));

    if (name.kind != END)
    {
//        debug("FUNC [%s] %s%s%s [%u..%u]\n", file.path, RED,
//            name.str().c_str(), OFF,
//            file.lineno(lo(func)), file.lineno(hi(func)));
        NodePtr f(new Func(file, lo(func), hi(func), name, Ps, body));
        auto i = ITEMS.emplace(std::piecewise_construct,
            std::forward_as_tuple(name),
            std::forward_as_tuple(std::move(f)));
        SCOPES.insert(i->second);
    }
//    else
//        debug("FAIL [%s] [%u..%u] %s\n", file.path,
//            file.lineno(lo(func)), file.lineno(hi(func)), str(func).c_str());
}

static void parseField(const File &file, TSNode param, Decl &decl)
{
    for (auto child: param)
    {
        if (child == "field_identifier")
        {
            Chunk x(file, lo(child), hi(child), NAME);
            NodePtr e(new Empty(file, x.hi));
            decl.insertVar(x, e);
        }
        else if (child == "type_identifier")
        {
            Chunk t = Chunk(file, lo(child), hi(child), NAME);
            decl.insertType(t);
        }
        else if (param == "array_declarator" && child == "[")
            break;
        else
            parseField(file, child, decl);
    }
}


static void parseFields(const File &file, TSNode node,
    std::vector<NodePtr> &Fs)
{
    if (node == nullptr)
        return;
    for (auto child: node)
    {
        if (child == "field_declaration")
        {
            NodePtr node(new Decl(file, lo(child), hi(child)));
            Decl &decl = dynamic_cast<Decl &>(*node);
            parseField(file, child, decl);
            if (decl.size() > 0)
                Fs.push_back(std::move(node));
        }
        else if (child == "comment")
        {
            NodePtr c(new Comment(file, lo(child), hi(child)));
            Fs.push_back(std::move(c));
        }
    }
}

static Struct *parseStruct(const File &file, TSNode _struct)
{
    TSNode child = get(_struct, "name");
    if (child == nullptr || child != "type_identifier")
        return nullptr;
    Chunk name(file, lo(child), hi(child), NAME);
    std::vector<NodePtr> Fs;
    child = get(_struct, "body");
    NodePtr body(nullptr);
    if (child != nullptr)
    {
        parseFields(file, child, Fs);
        body = NodePtr(new StructBody(file, lo(child), hi(child), Fs));
    }
    else
        body = NodePtr(new Empty(file, hi(_struct)));

//    debug("STRUCT [%s] %s%s%s [%u..%u]\n", file.path, GREEN,
//        name.str().c_str(), OFF,
//        file.lineno(lo(_struct)), file.lineno(hi(_struct)));

    NodePtr s(new Struct(file, lo(_struct), hi(_struct), name, body));
    auto i = ITEMS.emplace(std::piecewise_construct,
        std::forward_as_tuple(name),
        std::forward_as_tuple(std::move(s)));
    SCOPES.insert(i->second);
    return &dynamic_cast<Struct &>(*i->second);
}

static void parseEnums(const File &file, TSNode node,
    std::vector<NodePtr> &Es)
{
    if (node == nullptr)
        return;
    Node *prev = nullptr;
    for (auto child: node)
    {
        if (child == "enumerator")
        {
            TSNode node = child;
            child = get(node, "name");
            Chunk name(file, lo(child), hi(child), NAME);
            NodePtr val = parseExpr(file, get(node, "value"));
            if (val == nullptr)
                val = NodePtr(new Empty(file, hi(child)));
            NodePtr item(new EnumItem(file, lo(child), hi(child), name, val));
            prev = item.get();
            Es.push_back(std::move(item));
            continue;
        }
        else if (child == "comment")
        {
            NodePtr c(new Comment(file, lo(child), hi(child)));
            Es.push_back(std::move(c));
        }
        else if (child == "," && prev != nullptr)
            prev->hi = hi(child);
        prev = nullptr;
    }
}

static Enum *parseEnum(const File &file, TSNode _enum)
{
    TSNode child = get(_enum, "name");
    Chunk name;
    if (child != nullptr)
        name = Chunk(file, lo(child), hi(child), NAME);
    std::vector<NodePtr> Es;
    child = get(_enum, "body");
    NodePtr body(nullptr);
    if (child != nullptr)
    {
        parseEnums(file, child, Es);
        body = NodePtr(new EnumBody(file, lo(child), hi(child), Es));
    }
    else
        body = NodePtr(new Empty(file, hi(_enum)));

//    debug("ENUM [%s] %s%s%s [%u..%u]\n", file.path, GREEN,
//        (name.empty()? "": name.str().c_str()), OFF,
//        file.lineno(lo(_enum)), file.lineno(hi(_enum)));

    NodePtr e(new Enum(file, lo(_enum), hi(_enum), name, body));
    auto i = ITEMS.emplace(std::piecewise_construct,
        std::forward_as_tuple(name.empty()? *e: name),
        std::forward_as_tuple(std::move(e)));
    SCOPES.insert(i->second);
    return &dynamic_cast<Enum &>(*i->second);
}

static void parseTypedefNames(const File &file, TSNode node, std::vector<Chunk> &names)
{
    if (node == nullptr || node == "type_definition_type")
        return;
    if (node == "type_identifier")
    {
        Chunk t(file, lo(node), hi(node), NAME);
        names.push_back(t);
    }
    else if (node == "array_declarator" || node == "function_declarator")
        parseTypedefNames(file, get(node, "declarator"), names);
    else
    {
        for (auto child: node)
            parseTypedefNames(file, child, names);
    }
}

static void parseTypedef(const File &file, TSNode _typedef)
{
    TSNode child = get(_typedef, "type");
    NodePtr type(nullptr);
    if (child == nullptr)
        return;
    else if ((child == "struct_specifier" || child == "union_specifier") &&
                get(child, "body") != nullptr)
    {
        TSNode _struct = child;
        child = get(_struct, "name");
        Chunk name;
        if (child != nullptr)
            name = Chunk(file, lo(child), hi(child), NAME);
        std::vector<NodePtr> Fs;
        child = get(_struct, "body");
 	    parseFields(file, child, Fs);
    	NodePtr body(new StructBody(file, lo(child), hi(child), Fs));
        type = NodePtr(new Struct(file, lo(_struct), hi(_struct), name, body));
    }
    else if (child == "enum_specifier" && get(child, "body") != nullptr)
    {
        TSNode _enum = child;
        child = get(_enum, "name");
        Chunk name;
        if (child != nullptr)
            name = Chunk(file, lo(child), hi(child), NAME);
        std::vector<NodePtr> Es;
        child = get(_enum, "body");
 	    parseEnums(file, child, Es);
    	NodePtr body(new EnumBody(file, lo(child), hi(child), Es));
        type = NodePtr(new Enum(file, lo(_enum), hi(_enum), name, body));
    }
    else
        type = NodePtr(new Type(file, lo(child), hi(child)));

    std::vector<Chunk> names;
    parseTypedefNames(file, get(_typedef, "declarator"), names);
    if (names.size() == 0)
        return;

    NodePtr t(new Typedef(file, lo(_typedef), hi(_typedef), type, names));
    Typedef &tdef = dynamic_cast<Typedef &>(*t);
    auto i = ITEMS.emplace(Chunk(tdef), std::move(t));
    SCOPES.insert(i->second);
 
//    debug("TYPEDEF [%s] %s%s%s [%u..%u]\n", file.path, GREEN,
//        i->second->str().c_str(), OFF,
//        file.lineno(lo(_typedef)), file.lineno(hi(_typedef)));
}

static void parseItems(const File &file, TSNode root, int depth,
    std::vector<Chunk> &includes)
{
    Node *prev = nullptr;
    debug("%s%s%s:\n", GREEN, file.path, OFF);

    for (auto child: root)
    {
        debug("\t%u: %s%s%s\n", file.lineno(lo(child)), MAGENTA,
            ts_node_type(child), OFF);
        if (child == "function_definition")
            parseFunc(file, child);
        else if (child == "struct_specifier")
        {
            prev = parseStruct(file, child);
            continue;
        }
        else if (child == "union_specifier")
        {
            prev = parseStruct(file, child);
            continue;
        }
        else if (child == "enum_specifier")
        {
            prev = parseEnum(file, child);
            continue;
        }
        else if (child == "type_definition")
            parseTypedef(file, child);
        else if (child == "declaration")
        {
            NodePtr d(new Decl(file, lo(child), hi(child)));
            Decl &decl = dynamic_cast<Decl &>(*d);
            parseDecl(file, child, decl);
            auto i = ITEMS.emplace(Chunk(decl), std::move(d));
            SCOPES.insert(i->second);
        }
        else if (child == "comment")
        {
            NodePtr c(new Comment(file, lo(child), hi(child)));
            auto i = ITEMS.emplace(Chunk(*c), std::move(c));
            SCOPES.insert(i->second);
        }
        else if (child == "preproc_def" || child == "preproc_function_def")
        {
            Chunk name  = parseChunk(file, get(child, "name"), NAME); 
            Chunk value = parseChunk(file, get(child, "value"), VALUE);
            if (!name.empty() && !value.empty())
            {
                NodePtr d(new Define(file, lo(child), hi(child), name, value));
                auto i = ITEMS.emplace(name, std::move(d));
                SCOPES.insert(i->second);
            }
        }
        else if (child == "preproc_include")
        {
            Chunk path = parseChunk(file, get(child, "path"), STRING);
            if (!path.empty())
            {
                NodePtr i(new Include(file, lo(child), hi(child), path));
                Include &inc = dynamic_cast<Include &>(*i);
                auto j = ITEMS.emplace(Chunk(inc), std::move(i));
                SCOPES.insert(j->second);
                path = getIncludePath(path);
                if (!path.empty())
                    includes.push_back(path);
            }
        }
        else if (child == "preproc_if" || child == "preproc_ifdef" ||
                 child == "preproc_elif" || child == "preproc_elifdef" ||
                 child == "preproc_else" || child == "linkage_specification" ||
                 child == "ERROR")
        {
            TSNode node = child;
            parseItems(file, node, depth, includes);
        }
        else if (child == "ERROR")
        {
            TSNode node = child;
            for (auto child: node)
                debug("%s%s%s\n", RED, str(child).c_str(), OFF);
        }
        else if (child == ";" && prev != nullptr)
            prev->hi = hi(child);
        prev = nullptr;
    }
}

#if 0
/*
 * Works arounds tree-sitter-c parsing limitations/bugs (?) by dropping a
 * token and attempting to re-parse.  Seems to work well in a lot of cases.
 */
static void parseItemsAgain(const File &file, TSNode block, int depth,
    int skip, std::vector<Chunk> &includes)
{
    if (depth < 0)
        return;     // Give up
    depth--;

    auto i = begin(block);
    if (i == end(block))
        return;
    for (int j = 0; j < skip && i != end(block); j++)
        ++i;
    if (i == end(block))
        return;
    uint32_t lb = lo(*i), ub = hi(block);
    if (lb >= ub)
        return;

    const char *src = &file[0];
    TSTree *tree = ts_parser_parse_string(parser, nullptr, src + lb, ub - lb);
    ts_parser_reset(parser);
    TSPoint extent = {file.lineno(lb), 1};
    TSNode root = ts_tree_root_node_with_offset(tree, lb, extent);
    parseItems(file, root, depth, includes);
    ts_tree_delete(tree);
}
#endif

static void parseModule(const File &file, std::vector<Chunk> &includes)
{
    initParser();

    const char *src = &file[0];
    TSTree *tree = ts_parser_parse_string(parser, nullptr, src, file.size());
    ts_parser_reset(parser);
    TSNode root = ts_tree_root_node(tree);
    debug("PARSE %s%s%s (%u) [%s]\n", YELLOW, file.path, OFF,
        file.size(), ts_node_type(root));
    parseItems(file, root, /*depth=*/16, includes);
    ts_tree_delete(tree);
}

