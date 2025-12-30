/*
      _         _        ____              
     / \  _   _| |_ ___ | __ ) _   _  __ _ 
    / _ \| | | | __/ _ \|  _ \| | | |/ _` |
   / ___ \ |_| | || (_) | |_) | |_| | (_| |
  /_/   \_\__,_|\__\___/|____/ \__,_|\__, |
                                     |___/ 
  Gregory J. Duck
*/

#include <cassert>
#include <cerrno>
#include <cctype>
#include <climits>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <ftw.h>
#include <getopt.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include "itree.cpp"

#define PURE        __attribute__((__const__))

#define RED         (option_tty? "\33[31m": "")
#define GREEN       (option_tty? "\33[32m": "")
#define YELLOW      (option_tty? "\33[33m": "")
#define BLUE        (option_tty? "\33[34m": "")
#define MAGENTA     (option_tty? "\33[35m": "")
#define CYAN        (option_tty? "\33[36m": "")
#define OFF         (option_tty? "\33[0m" : "")

#define STR2(x)     #x
#define STR(x)      STR2(x)

static bool option_tty     = false;
static uint32_t option_gap = 16;
static bool option_debug   = false;

#undef NDEBUG

/*
 * Report an error and exit.
 */
static __attribute__((__noreturn__)) void error(const char *msg, ...)
{
    fprintf(stderr, "%serror%s : ", RED, OFF);
    va_list ap;
    va_start(ap, msg);
    vfprintf(stderr, msg, ap);
    va_end(ap);
    putc('\n', stderr);
    exit(EXIT_FAILURE);
}

/*
 * Print a warning message.
 */
static void warning(const char *msg, ...)
{
    if (!option_debug)
        return;
    fprintf(stderr, "%swarning%s : ", YELLOW, OFF);
    va_list ap;
    va_start(ap, msg);
    vfprintf(stderr, msg, ap);
    va_end(ap);
    putc('\n', stderr);
}

/*
 * Print a debug message.
 */
static void debug(const char *msg, ...)
{
    if (!option_debug)
        return;
    va_list ap;
    va_start(ap, msg);
    vfprintf(stderr, msg, ap);
    va_end(ap);
}

static void *xmalloc(size_t size)
{
    void *ptr = malloc(size);
    if (ptr == NULL)
        error("failed to allocated %zu bytes of memory: %s", size,
            strerror(errno));
    return ptr;
}
static void xfree(void *ptr)
{
    free(ptr);
}
static char *xstrdup(const char *str)
{
    size_t len = strlen(str);
    char *alt = (char *)xmalloc(len+1);
    memcpy(alt, str, len+1);
    return alt;
}

struct CStrCmp
{
    bool operator()(const char *a, const char *b) const
    {
        return (strcmp(a, b) < 0);
    }
};

struct File;
struct Loc
{
    uint32_t id;            // File ID
    uint32_t pos;           // File offset

    Loc(void) : id(0), pos(0)
    {
        ;
    }
    Loc(uint32_t id, uint32_t pos) : id(id), pos(pos)
    {
        ;
    }

    const File &file(void) const;
    unsigned lineno(void) const;
    const char *filename(void) const;

    static Loc min(void)
    {
        return Loc(0, 0);
    }
    static Loc max(void)
    {
        return Loc(UINT32_MAX, UINT32_MAX);
    }

    Loc &operator=(uint32_t npos)
    {
        pos = npos;
        return *this;
    }
    bool operator==(const Loc &loc) const
    {
        return (id == loc.id && pos == loc.pos);
    }
    bool operator!=(const Loc &loc) const
    {
        return !(*this == loc);
    }
    bool operator<(const Loc &loc) const
    {
        return (id != loc.id? id < loc.id: pos < loc.pos);
    }
    bool operator>=(const Loc &loc) const
    {
        return !(*this < loc);
    }
    bool operator>(const Loc &loc) const
    {
        return (id != loc.id? id > loc.id: pos > loc.pos);
    }
    bool operator<=(const Loc &loc) const
    {
        return !(*this > loc);
    }
    Loc operator+(uint32_t i) const
    {
        return Loc(id, pos+i);
    }
    Loc operator-(uint32_t i) const
    {
        return Loc(id, pos-i);
    }
    Loc &operator--(int x)
    {
        pos = (pos == 0? 0: pos-1);
        return *this;
    }
    Loc &operator++(int x)
    {
        pos++;
        return *this;
    }

    std::string str(void) const;
};

/*
 * Get the ID from a bound.
 */
static inline uint32_t id(size_t b)
{
    return ((uint32_t)(b >> 32));
}

/*
 * Get the pos from a bound.
 */
static inline uint32_t pos(size_t b)
{
    return (uint32_t)b;
}

/*
 * Check for suffix.
 */
static bool suffix(const char *path, const char *ext)
{
    size_t elen = strlen(ext), plen = strlen(path);
    if (elen > plen) return false;
    return (strcmp(path + plen - elen, ext) == 0);
}

template <class T>
struct Data
{
    const size_t datasz;                // Data size
    const T *const data;                // Data
    const T oob;                        // OOB-element

    Data(const T *data, size_t size, T oob = 0) :
        datasz(size), data(data), oob(oob)
    {
        ;
    }

    const T &operator[](size_t i) const
    {
        if (i >= datasz)
            return oob;
        return data[i];
    }

    size_t size(void) const
    {
        return datasz;
    }
};

struct File
{
    // Each file is assigned an id, which can be used to retrieve the file.
    // This allows for a more compact storage of files, rather than
    // pointers or references.
    static std::vector<const File *> files;

    const char *path;                   // File path
    Data<char> file;                    // File contents
    Data<uint32_t> lines;               // File lines
    uint32_t id;                        // File ID

    File(const char *path, const char *data, size_t size,
        const uint32_t *lines, size_t linesz) :
        path(path), file(data, size, EOF),
        lines(lines, linesz), id(files.size()+1)
    {
        files.push_back(this);
    }

    Loc lb(void) const
    {
        return Loc(id, 0);
    }
    Loc ub(void) const
    {
        return Loc(id, file.size());
    }

    /*
     * Map a position to a line number.
     */
    uint32_t lineno(uint32_t pos) const
    {
        ssize_t lo = 1, hi = lines.size()-2;
        while (lo <= hi)
        {
            ssize_t mid = (lo + hi) / 2;
            if (pos < lines[mid])
                hi = mid-1;
            else if (pos > lines[mid+1]-1)
                lo = mid+1;
            else
                return mid;
        }
        return lo;
    }

    /*
     * Map a lineno to a position.
     */
    Loc pos(int32_t lineno) const
    {
        if (lineno <= 0)
            return lb();
        if ((size_t)lineno > lines.size())
            return ub();
        return Loc(id, lines[lineno]);
    }

    /*
     * Get the file size.
     */
    uint32_t size(void) const
    {
        return (uint32_t)file.size();
    }

    /*
     * Lookup the ith character of a file.
     */
    const char &operator[](size_t i) const
    {
        return file[i];
    }

    /*
     * Get the file object associated with the ID.
     */
    static PURE const File &get(uint32_t id)
    {
        return *files.at(id-1);
    }
};
std::vector<const File *> File::files;
typedef std::map<const char *, File, CStrCmp> Files;
typedef std::multimap<const char *, const char *, CStrCmp> Index;

static Files FILES;        // All loaded source files
static Index INDEX;        // Filename -> absolute path

const File &Loc::file(void) const
{
    return File::get(id);
}
unsigned Loc::lineno(void) const
{
    return file().lineno(pos);
}
const char *Loc::filename(void) const
{
    return file().path;
}
std::string Loc::str(void) const
{
    std::string s;
    const File &f = file();
    s += f.path;
    s += ':';
    s += std::to_string(f.lineno(pos));
    return s;
}

/*
 * Read a file into memory.  The memory should never be free'ed.
 */
static const char *readFile(const char *path, size_t size)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        warning("failed to open file \"%s\": %s", path, strerror(errno));
        return nullptr;
    }
    char *data = nullptr;
    const size_t MAP_MIN = 4 * 4096;
    if (size >= MAP_MIN)
    {
        data = (char *)mmap(nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
        if ((void *)data == MAP_FAILED)
        {
            warning("failed to map file \"%s\": %s", path, strerror(errno));
            data = nullptr;
        }
    }
    if (data == nullptr)
    {
        data = (char *)xmalloc(size);
        for (ssize_t i = 0; i < (ssize_t)size; )
        {
            ssize_t r = read(fd, data + i, size - i);
            if (r <= 0)
            {
                warning("failed to read file \"%s\": %s", path, strerror(errno));
                close(fd);
                xfree(data);
                return nullptr;
            }
            i += r;
        }
    }

    close(fd);
    return data;
}

/*
 * Get the absolute path of a file.
 */
static const char *getAbsolutePath(const char *file)
{
    const char *path = realpath(file, nullptr);
    return path;
}

/*
 * Get the basename of a file.
 */
static const char *getBasename(const char *path)
{
    char *tmp = xstrdup(path);
    char *base = basename(tmp);
    base = xstrdup(base);
    xfree((void *)tmp);
    return base;
}

/*
 * Resolve a filename.
 */
static void resolvePath(const char *path,
        std::vector<const char *> &candidates)
{
    std::vector<std::string> dirs;
    const char *ptr = path;
    while (ptr != nullptr)
    {
        std::string dir;
        const char *next = strchr(ptr, '/');
        if (next == nullptr)
            dir += ptr;
        else
            dir.append(ptr, next-ptr+1);
        ptr = (next == nullptr? nullptr: next+1);
        if (dir == "/" || dir == "")
        {
            if (dirs.size() == 0)
                dirs.push_back(dir);
        }
        else if (dir == "./" || dir == ".")
            ;
        else if (dir == "../" || dir == "..")
        {
            if (dirs.size() > 0)
                dirs.pop_back();
        }
        else
            dirs.push_back(dir);
    }
    std::string normal;
    for (const auto &dir: dirs)
        normal += dir;
    path = normal.c_str();
    const char *base = getBasename(path);
    for (auto i = INDEX.find(base);
        i != INDEX.end() && strcmp(i->first, base) == 0; ++i)
    {
        if (suffix(i->second, path))
            candidates.push_back(i->second);
    }
    xfree((void *)base);
}

/*
 * File tree walk callback.
 */
static int treeWalkCallback(const char *path, const struct stat *buf, int type,
    struct FTW *ftwbuf)
{
    if (type != FTW_F)
        return 0;
    if (!suffix(path, ".c") && !suffix(path, ".h") &&
            !suffix(path, ".cpp") && !suffix(path, ".hpp") &&
            !suffix(path, ".java"))
        return 0;
    size_t size = buf->st_size;
    if (size > UINT32_MAX)
        return 0;
    path = getAbsolutePath(path);
    if (path == nullptr)
        return 0;

    const char *base = getBasename(path);
    INDEX.insert({base, path});

    return 0;
}

/*
 * Build the file index.
 */
static void buildIndex(const char *path)
{
    if (nftw(path, treeWalkCallback, /*nopenfd=*/64, FTW_PHYS) < 0)
        error("failed to walk \"%s\": %s", path, strerror(errno));
}

/********************************************************************/
/* TOKENS                                                           */
/********************************************************************/

enum Kind : int
{
    END = 0,
    EDIT = 1000,
    NAME,
    FUNC_DECL,
    STRUCT_DECL,
    ENUM_DECL,
    TYPEDEF,
    TYPE,
    COMMENT,
    STRING,
    GAP,
    LINE,
    DECL,
    EXPR,
    CALL,
    BLOCK,
    PREPROC_IF,
    STRUCT_BODY,
    ENUM_BODY,
    ENUM_ITEM,
    DEFINE,
    VALUE,
    INCLUDE,
    EMPTY,
    STMT,
    IF_STMT,
    FOR_STMT,
    WHILE_STMT,
    DO_WHILE_STMT,
    SWITCH_STMT,
    RETURN_STMT,
    CASE_STMT,
    DEFAULT_STMT,
    BREAK_STMT,
    CONTINUE_STMT,
    GOTO_STMT,
    LABEL_STMT,
};

/*
 * A "chunk" represents some part of a file.  Pass-by-copy.
 */
struct Chunk
{
    uint32_t id;                // Chunk file ID
    uint32_t lo;                // Chunk lo
    uint32_t hi;                // Chunk hi
    int kind;                   // Chunk kind (abstraction)

    Chunk(void) : id(0), lo(0), hi(0), kind(END)
    {
        ;
    }
    Chunk(const File &file, uint32_t lo, uint32_t hi, int kind = END) :
        id(file.id), lo(lo), hi(hi), kind(kind)
    {
        ;
    }
    Chunk(const Chunk &c, uint32_t lo, uint32_t hi) :
        id(c.id), lo(lo), hi(hi), kind(c.kind) 
    {
        ;
    }
    Chunk(const Chunk &c, uint32_t lo, uint32_t hi, int kind) :
        id(c.id), lo(lo), hi(hi), kind(kind) 
    {
        ;
    }

    Loc lb(void) const
    {
        return Loc(id, lo);
    }
    Loc ub(void) const
    {
        return Loc(id, hi);
    }

    size_t size(void) const
    {
        return hi - lo;
    }
    bool empty(void) const
    {
        return (lo >= hi);
    }
    const char *data(size_t pos = 0) const
    {
        const File &file = File::get(id);
        return &file[pos];
    }
    void clear(void)
    {
        kind = END;
        id = lo = hi = 0;
    }

    bool operator==(const Chunk &c) const
    {
        if (kind != c.kind || size() != c.size())
            return false;
        return (memcmp(data(lo), c.data(c.lo), size()) == 0);
    }
    bool operator!=(const Chunk &c) const
    {
        return !(*this == c);
    }
    bool operator<(const Chunk &c) const
    {
        if (kind != c.kind)
            return (kind < c.kind);
        int cmp = memcmp(data(lo), c.data(c.lo), std::min(size(), c.size()));
        if (cmp != 0)
            return (cmp < 0);
        return (size() < c.size());
    }
    bool operator<=(const Chunk &c) const
    {
        if (kind != c.kind)
            return (kind < c.kind);
        int cmp = memcmp(data(lo), c.data(c.lo), std::min(size(), c.size()));
        if (cmp != 0)
            return (cmp < 0);
        return (size() <= c.size());
    }
    bool operator>(const Chunk &c) const
    {
        return !(*this <= c);
    }
    bool operator>=(const Chunk &c) const
    {
        return !(*this < c);
    }

    bool operator==(const char *s) const
    {
        if (size() != (uint32_t)strnlen(s, UINT32_MAX))
            return false;
        return (memcmp(data(lo), s, size()) == 0);
    }
    bool operator!=(const char *s) const
    {
        return !(*this == s);
    }

    bool intersects(const Chunk &c) const
    {
        return (id == c.id && std::max(lo, c.lo) <= std::min(hi, c.hi));
    }
    bool contains(const Chunk &c) const
    {
        return (id == c.id && lo <= c.lo && hi >= c.hi);
    }

    const File &file(void) const
    {
        return File::get(id);
    }
    char operator[](size_t i) const
    {
        if (i >= size())
            return '\0';
        const File &file = File::get(id);
        return file[i + lo];
    }

    void print(FILE *stream) const
    {
        fwrite(data(lo), sizeof(char), size(), stream);
    }

    std::string str(void) const
    {
        return std::string(data(lo), hi - lo);
    }
};

/********************************************************************/
/* TOKENIZER                                                        */
/********************************************************************/

static void tokenize(Chunk x, std::vector<Chunk> &names)
{
    const char *data = x.data();
    for (uint32_t i = x.lo; i < x.hi; i++)
    {
        if (isalpha(data[i]) || data[i] == '_')
        {
            uint32_t lo = i;
            for (i++; i < x.hi && (isalnum(data[i]) || data[i] == '_'); i++)
                ;
            Chunk name(x, lo, i, NAME);
            names.push_back(name);
        }
    }
    names.shrink_to_fit();
}

/********************************************************************/
/* PARSER                                                           */
/********************************************************************/

/*
 * Abstract Syntax Tree (AST).
 */
struct Node;
typedef std::unique_ptr<Node> NodePtr;
struct Node : public Chunk
{
    Node(const File &file, uint32_t lo, uint32_t hi, int kind) :
        Chunk(file, lo, hi, kind)
    {
        ;
    }

    virtual ~Node()
    {
        ;
    }

    struct iterator
    {
        const NodePtr *ptr;

        iterator(const NodePtr *ptr) : ptr(ptr)
        {
            ;
        }
        iterator(const iterator &i) : ptr(i.ptr)
        {
            ;
        }

        const NodePtr &operator*(void)
        {
            return *ptr;
        }
        const NodePtr &operator->(void)
        {
            return *ptr;
        }
        const NodePtr &operator[](ssize_t i) const
        {
            return ptr[i];
        }
        void operator++(void)
        {
            ptr++;
        }
        void operator--(void)
        {
            ptr--;
        }
        bool operator==(const iterator &i)
        {
            return (ptr == i.ptr);
        }
        bool operator!=(const iterator &i)
        {
            return (ptr != i.ptr);
        }
    };

    virtual iterator begin(void) const
    {
        return iterator(nullptr);
    };
    virtual iterator end(void) const
    {
        return iterator(nullptr);
    }

    virtual iterator getCond(void) const
    {
        return iterator(nullptr);
    }
    virtual iterator getBody(void) const
    {
        return iterator(nullptr);
    }
};
#define BEGIN()                                                             \
    iterator begin(void) const                                              \
    {                                                                       \
        return iterator(child);                                             \
    }
#define END()                                                               \
    iterator end(void) const                                                \
    {                                                                       \
        return iterator(child + sizeof(child) / sizeof(child[0]));          \
    }
#define DEFAULT(name)                                                       \
    iterator name(void) const                                               \
    {                                                                       \
        return end();                                                       \
    }

struct Empty : public Node
{
    Empty(const File &file, uint32_t pos) :
        Node(file, pos, pos, EMPTY)
    {
        ;
    }
    Empty(const NodePtr &node) :
        Node(node->file(), node->hi, node->hi, EMPTY)
    {
        ;
    }
    Empty(const NodePtr &node, uint32_t pos) :
        Node(node->file(), pos, pos, EMPTY)
    {
        ;
    }
};
struct Comment : public Node
{
    Comment(const File &file, uint32_t lo, uint32_t hi) :
        Node(file, lo, hi, COMMENT)
    {
        ;
    }
};
struct IfThenElse : public Node
{
    NodePtr child[3];

    enum Child : int
    {
        COND = 0,
        THEN = 1,
        ELSE = 2
    };

    IfThenElse(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &if_, NodePtr &then_) :
        Node(file, lo, hi, IF_STMT),
        child{std::move(if_), std::move(then_), NodePtr(new Empty(file, hi))}
    {
        ;
    }
    IfThenElse(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &if_, NodePtr &then_, NodePtr &else_) :
        Node(file, lo, hi, IF_STMT),
        child{std::move(if_), std::move(then_), std::move(else_)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[COND]);
    }
    DEFAULT(getBody);

    iterator getThen(void) const
    {
        return iterator(&child[THEN]);
    }
    iterator getElse(void) const
    {
        return iterator(&child[ELSE]);
    }
};
struct For : public Node
{
    NodePtr child[4];

    For(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &init_, NodePtr &cond_, NodePtr &inc_, NodePtr &body_) :
        Node(file, lo, hi, FOR_STMT),
        child{std::move(init_), std::move(cond_), std::move(inc_),
            std::move(body_)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[1]);
    }
    iterator getBody(void) const
    {
        return iterator(&child[3]);
    }
};
struct While : public Node
{
    NodePtr child[2];

    While(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &cond_, NodePtr &body_) :
        Node(file, lo, hi, WHILE_STMT),
        child{std::move(cond_), std::move(body_)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[0]);
    }
    iterator getBody(void) const
    {
        return iterator(&child[1]);
    }
};
struct DoWhile : public Node
{
    NodePtr child[2];

    DoWhile(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &body_, NodePtr &cond_) :
        Node(file, lo, hi, DO_WHILE_STMT),
        child{std::move(body_), std::move(cond_)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[1]);
    }
    iterator getBody(void) const
    {
        return iterator(&child[0]);
    }
};
struct Switch : public Node
{
    NodePtr child[2];

    enum Child : int
    {
        COND = 0,
        BODY = 1
    };

    Switch(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &expr_, NodePtr &body_) :
        Node(file, lo, hi, SWITCH_STMT),
        child{std::move(expr_), std::move(body_)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[0]);
    }
    iterator getBody(void) const
    {
        return iterator(&child[1]);
    }
};
struct Case : public Node
{
    std::vector<NodePtr> child;

    enum Child : int
    {
        VAL = 0
    };

    Case(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &e, std::vector<NodePtr> &children) :
        Node(file, lo, hi, CASE_STMT)
    {
        child.push_back(std::move(e));
        for (auto &ast: children)
            child.push_back(std::move(ast));
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    iterator getCond(void) const
    {
        return iterator(&child[0]);
    }
    DEFAULT(getBody);
};
struct Default : public Node
{
    std::vector<NodePtr> child;

    Default(const File &file, uint32_t lo, uint32_t hi,
            std::vector<NodePtr> &children) :
        Node(file, lo, hi, DEFAULT_STMT), child(std::move(children))
    {
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Label : public Node
{
    NodePtr child[2];

    Label(const File &file, uint32_t lo, uint32_t hi, NodePtr &l, NodePtr &s) :
        Node(file, lo, hi, LABEL_STMT), child{std::move(l), std::move(s)}
    {
        ;
    }

    BEGIN();
    END();
    iterator getCond(void) const
    {
        return iterator(&child[0]);
    }
    iterator getBody(void) const
    {
        return iterator(&child[1]);
    }
};
struct Continue : public Node
{
    Continue(const File &file, uint32_t lo, uint32_t hi) :
        Node(file, lo, hi, CONTINUE_STMT)
    {
        ;
    }
};
struct Break : public Node
{
    Break(const File &file, uint32_t lo, uint32_t hi) :
        Node(file, lo, hi, BREAK_STMT)
    {
        ;
    }
};
struct Goto : public Node
{
    NodePtr child[1];

    Goto(const File &file, uint32_t lo, uint32_t hi, NodePtr &l) :
        Node(file, lo, hi, GOTO_STMT), child{std::move(l)}
    {
        ;
    }

    BEGIN();
    END();
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Return : public Node
{
    NodePtr child[1];

    Return(const File &file, uint32_t lo, uint32_t hi, NodePtr &v) :
        Node(file, lo, hi, RETURN_STMT), child{std::move(v)}
    {
        ;
    }
    Return(const File &file, uint32_t lo, uint32_t hi) :
        Node(file, lo, hi, RETURN_STMT), child{NodePtr(new Empty(file, hi))}
    {
        ;
    }

    BEGIN();
    END();
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Stmt : public Node
{
    NodePtr child[1];

    Stmt(const File &file, uint32_t lo, uint32_t hi, NodePtr &e) :
        Node(file, lo, hi, STMT), child{std::move(e)}
    {
        ;
    }

    BEGIN();
    END();
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Block : public Node
{
    std::vector<NodePtr> child;

    Block(const File &file, uint32_t lo, uint32_t hi,
            std::vector<NodePtr> &children) :
        Node(file, lo, hi, BLOCK), child(std::move(children))
    {
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);

    const NodePtr &back(void) const
    {
        return child.back();
    }
};
struct PreprocIf : public Node
{
    std::vector<NodePtr> child;

    PreprocIf(const File &file, uint32_t lo, uint32_t hi,
            std::vector<NodePtr> &children) :
        Node(file, lo, hi, PREPROC_IF), child(std::move(children))
    {
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Decl : public Node
{
    std::vector<NodePtr> child;
    std::map<Chunk, size_t> vars;
    std::set<Chunk> types;              // Type names

    Decl(const File &file, uint32_t lo, uint32_t hi) :
        Node(file, lo, hi, DECL)
    {
        ;
    }

    void insertVar(Chunk x, NodePtr &val)
    {
        vars.insert({x, child.size()});
        child.push_back(std::move(val));
    }

    void insertType(Chunk t)
    {
        types.insert(t);
    }

    size_t size(void) const
    {
        return vars.size();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
typedef std::unique_ptr<Decl> DeclPtr;

struct Call : public Node
{
    Chunk func;
    std::vector<NodePtr> child;

    Call(const File &file, uint32_t lo, uint32_t hi,
            Chunk func, std::vector<NodePtr> &args) :
            Node(file, lo, hi, CALL), func(func), child(std::move(args))
    {
        ;
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Expr : public Node
{
    const std::vector<Chunk> names;
    const std::vector<Chunk> types;
    const std::vector<Chunk> fields;
    const std::vector<Chunk> lvals;

    const std::vector<NodePtr> child;

    Expr(const File &file, uint32_t lo, uint32_t hi,
            const std::set<Chunk> &names,
            const std::set<Chunk> &types,
            const std::set<Chunk> &fields,
            const std::set<Chunk> &lvals,
            std::vector<NodePtr> &calls) :
        Node(file, lo, hi, EXPR),
        names(names.begin(), names.end()),
        types(types.begin(), types.end()),
        fields(fields.begin(), fields.end()),
        lvals(lvals.begin(), lvals.end()),
        child(std::move(calls))
    {
        ;
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};

/*
 * Variable information, including declaration & users
 */
struct Var
{
    Chunk x;                        // Variable name
    const Decl &decl;               // Variable declaration
    uint32_t lo, hi;                // Variable scope

    Var(Chunk x, const Decl &decl, uint32_t lo, uint32_t hi) :
            x(x), decl(decl), lo(lo), hi(hi)
    {
        ;
    }

    bool contains(const NodePtr &ast) const
    {
        return (ast->lo >= lo && ast->hi <= hi);
    }
    bool contains(const Var &v) const
    {
        return (v.lo >= lo && v.hi <= hi);
    }

    size_t lb(void)
    {
        return (size_t)lo;
    }
    size_t ub(void)
    {
        return (size_t)hi;
    }
};
static void expandMacros(const Chunk &n, std::set<Chunk> &names);
struct Vars
{
    std::multimap<Chunk, Var> vars;
    std::vector<const Var *>  empty;
    std::map<const Expr *, std::vector<const Var *>>  e2v;      // Usage
    std::map<const Var *,  std::vector<const Expr *>> v2e;      // Users
    std::map<const Decl *, std::vector<const Var *>>  d2v;      // Decl -> var

    const std::vector<const Var *> &get(const Expr &e) const
    {
        auto i = e2v.find(&e);
        return (i == e2v.end()? empty: i->second);
    }
    const std::vector<const Var *> &get(const Decl &d) const
    {
        auto i = d2v.find(&d);
        return (i == d2v.end()? empty: i->second);
    }

    void getAll(const Expr &e, std::set<const Var *> &vars) const
    {
        for (const auto *v: get(e))
            vars.insert(v);
        for (auto &child: e)
        {
            const Call &call = dynamic_cast<const Call &>(*child);
            for (auto &child: call)
            {
                const Expr &arg = dynamic_cast<const Expr &>(*child);
                getAll(arg, vars);
            }
        }
    }
#if 0
	void getAll(const Decl &d, std::set<const Var *> &vars) const
	{
		for (const auto *v: get(d))
            vars.insert(v);
        for (auto &child: d)
        {
            const Expr &arg = dynamic_cast<const Expr &>(*child);
            getAll(arg, vars);
        }
	}
#endif

    void insert(Chunk x, const Decl &decl, uint32_t lo, uint32_t hi)
    {
        auto i = vars.emplace(std::piecewise_construct,
                std::forward_as_tuple(x),
                std::forward_as_tuple(x, decl, std::max(lo, decl.lo), hi));
        std::vector<const Var *> tmp;
        auto j = d2v.insert({&decl, tmp});
        j.first->second.push_back(&i->second);
    }

    void addUse(const NodePtr &ast)
    {
        const Expr &expr = dynamic_cast<Expr &>(*ast);
//        debug("%s%s%s: ", RED, expr.str().c_str(), OFF);
        for (const auto &n: expr.names)
        {
            std::set<Chunk> names;
            expandMacros(n, names);
            for (const auto &m: names)
            {
                auto j = vars.find(m), jend = vars.end(), k = vars.end();
                for (; j != jend; ++j)
                {
                    if (j->second.x != m)
                        break;
                    if (!j->second.contains(ast))
                        continue;
                    if (k == jend)
                        k = j;
                    else if (k->second.contains(j->second))
                        k = j;
                }
                if (k == vars.end())
                    continue;
                auto &var = k->second;
//                debug("%s ", m.str().c_str());
                std::vector<const Var *> ex;
                auto x = e2v.insert({&expr, ex});
                x.first->second.push_back(&var);
                std::vector<const Expr *> ey;
                auto y = v2e.insert({&var, ey});
                y.first->second.push_back(&expr);
            }
        }
        for (const auto &child: expr)
        {
            const Call &call = dynamic_cast<const Call &>(*child);
            for (const auto &child: call)
                addUse(child);
        }
//      debug("\n");
    }

    void shrink(void)
    {
        for (auto &entry: e2v)
            entry.second.shrink_to_fit();
        for (auto &entry: v2e)
            entry.second.shrink_to_fit();
        for (auto &entry: d2v)
            entry.second.shrink_to_fit();
//        for (auto &entry: e2v)
//        {
//            debug("%s%s%s: ", RED, entry.first->str().c_str(), OFF);
//            const auto &vs = entry.second;
//            for (const auto *v: vs)
//                debug("%s ", v->x.str().c_str());
//            fputc('\n', stderr);
//        }
    }
};
static void buildVars(const NodePtr &ast, uint32_t lo, uint32_t hi, Vars &Vs);

/*
 * An object of interest (function, type, etc.)
 */
struct Scope
{
    const NodePtr &node;

    Scope(const NodePtr &node) : node(node)
    {
        ;
    }

    Loc lb(void) const
    {
        return node->lb();
    }
    Loc ub(void) const
    {
        return node->ub();
    }
};
typedef interval::Tree<Scope, Loc> Scopes;

/*
 * A function definition.
 */
struct Func : public Node
{
    const Chunk name;
    std::vector<NodePtr> child;

    Func(const File &file, uint32_t lo, uint32_t hi,
            Chunk name, std::vector<NodePtr> &params, NodePtr &body) :
        Node(file, lo, hi, FUNC_DECL), name(name), child(std::move(params))
    {
        child.push_back(std::move(body));
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    iterator getBody(void) const
    {
        return iterator(&child.back());
    }

    /*
     * Analyze this function.
     */
    mutable Vars vars;
    mutable bool analyzed = false;
    void analyze(void) const
    {
        if (analyzed)
            return;

        auto iend = getBody();
        const NodePtr &body = *iend;
        for (auto i = begin(); i != iend; ++i)
        {
            const NodePtr &param = *i;
            const Decl &decl = dynamic_cast<Decl &>(*param);
            for (auto &entry: decl.vars)
            {
                Chunk x = entry.first;
                vars.insert(x, decl, body->lo, body->hi);
            }
        }

        buildVars(body, 0, INT32_MAX, vars);
        vars.shrink();

        analyzed = true;
    }
};

/*
 * A struct definition.
 */
struct StructBody : public Node
{
    std::vector<NodePtr> child;

    StructBody(const File &file, uint32_t lo, uint32_t hi,
            std::vector<NodePtr> &fields) :
        Node(file, lo, hi, STRUCT_BODY), child(std::move(fields))
    {
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Struct : public Node
{
    const Chunk name;
    NodePtr child[1];

    Struct(const File &file, uint32_t lo, uint32_t hi,
            Chunk name, NodePtr &body) :
        Node(file, lo, hi, STRUCT_DECL), name(name), child{std::move(body)}
    {
        ;
    }

    BEGIN();
    END();
    DEFAULT(getCond);
    iterator getBody(void) const
    {
        return iterator(&child[0]);
    }
};
typedef std::multimap<Chunk, const Node *> Fields;

/*
 * An enum definition.
 */
struct EnumItem : public Node
{
    Chunk name;
    NodePtr val;

    EnumItem(const File &file, uint32_t lo, uint32_t hi,
            Chunk name, NodePtr &val) :
        Node(file, lo, hi, ENUM_ITEM), name(name), val(std::move(val))
    {
        ;
    }
};
struct EnumBody : public Node
{
    std::vector<NodePtr> child;

    EnumBody(const File &file, uint32_t lo, uint32_t hi,
            std::vector<NodePtr> &items) :
        Node(file, lo, hi, ENUM_BODY), child(std::move(items))
    {
        child.shrink_to_fit();
    }

    iterator begin(void) const
    {
        return iterator(child.data());
    }
    iterator end(void) const
    {
        return iterator(child.data() + child.size());
    }
    DEFAULT(getCond);
    DEFAULT(getBody);
};
struct Enum : public Node
{
    const Chunk name;
    NodePtr child[1];

    Enum(const File &file, uint32_t lo, uint32_t hi,
            Chunk name, NodePtr &body) :
        Node(file, lo, hi, ENUM_DECL), name(name), child{std::move(body)}
    {
        ;
    }

    BEGIN();
    END();
    DEFAULT(getCond);
    iterator getBody(void) const
    {
        return iterator(&child[0]);
    }
};
typedef std::multimap<Chunk, const Node *> Enums;

/*
 * A (generic) type.
 */
struct Type : public Node
{
    Type(const File &file, uint32_t lo, uint32_t hi) :
            Node(file, lo, hi, TYPE)
    {
        ;
    }
};

/*
 * A typedef definition.
 */
struct Typedef : public Node
{
    NodePtr type;
    std::vector<Chunk> names;

    Typedef(const File &file, uint32_t lo, uint32_t hi,
            NodePtr &type, std::vector<Chunk> &names_0) :
        Node(file, lo, hi, TYPEDEF), type(std::move(type)),
        names(std::move(names_0))
    {
        names.shrink_to_fit();
    }
};
typedef std::multimap<Chunk, const Typedef *> Types;

/*
 * A #define macro
 */
struct Define : public Node
{
    Chunk name;
    Chunk value;
    std::vector<Chunk> names;

    Define(const File &file, uint32_t lo, uint32_t hi,
            Chunk name, Chunk value) :
        Node(file, lo, hi, DEFINE), name(name), value(value)
    {
        tokenize(value, names);
    }
};

/*
 * A #include directive.
 */
struct Include : public Node
{
    Chunk path;

    Include(const File &file, uint32_t lo, uint32_t hi,
            Chunk path) :
        Node(file, lo, hi, INCLUDE), path(path)
    {
        ;
    }
};

typedef std::multimap<Chunk, NodePtr> Items;
typedef std::multimap<Chunk, const Decl *> Globals;

static Items  ITEMS;
static Scopes SCOPES;

static Fields  FIELDS;
static Enums   ENUMS;
static Types   TYPES;
static Globals GLOBALS;

/*
 * Extract a pathname from a #include path.
 */
Chunk getIncludePath(Chunk path)
{
    if (path.size() < 2 ||
            (!(path[0] == '"' && path[path.size()-1] == '"') &&
             !(path[0] == '<' && path[path.size()-1] == '>')))
        return Chunk();
    // TODO: relative paths are not handled; so just remove relatative
    //       prefix as a temporary workaround:
    uint32_t offset = 1;
    while (path[offset] == '.' || path[offset] == '/')
        offset++;
    return Chunk(path, path.lo+offset, path.hi-1);
}

/*
 * Expand macros.
 */
static void expandMacros(const Chunk &n, std::set<Chunk> &names)
{
    if (!names.insert(n).second)
        return;
    for (auto i = ITEMS.find(n), iend = ITEMS.end();
            i != iend && i->first == n; ++i)
    {
        NodePtr &node = i->second;
        if (node->kind != DEFINE)
            continue;
        const Define &d = dynamic_cast<const Define &>(*node);
        for (const auto &m: d.names)
            expandMacros(m, names);
    }
}

#include "c-parser.cpp"

/*
 * Parse code.
 */
static void parseFile(const File &file, std::vector<Chunk> &includes)
{
    parseModule(file, includes);
}

/********************************************************************/
/* SUMMARY                                                          */
/********************************************************************/

/*
 * Annotations.
 */
typedef std::map<Loc, std::string> Annotations;

static bool intersects(const NodePtr &ast, uint32_t lo, uint32_t hi)
{
    return std::max(ast->lo, lo) <= std::min(ast->hi, hi);
}
// static bool contains(const NodePtr &ast, uint32_t lo, uint32_t hi)
// {
//     return ast->lo <= lo && ast->hi >= hi;
// }

/*
 * Write helper object.
 */
struct Writer
{
    FILE *stream;
    const Annotations &As;
    unsigned col = 0;

    Writer(FILE *stream, const Annotations &As) : stream(stream), As(As)
    {
        ;
    }

    const char *getColor(Chunk x)
    {
        switch (x.kind)
        {
            case GAP:
                return OFF;
            case COMMENT:
                return BLUE;
            case IF_STMT:
            case FOR_STMT:
            case WHILE_STMT:
            case DO_WHILE_STMT:
            case SWITCH_STMT:
            case BREAK_STMT:
            case CONTINUE_STMT:
            case GOTO_STMT:
            case RETURN_STMT:
            case CASE_STMT:
            case DEFAULT_STMT:
            case LABEL_STMT:
                return YELLOW;
            case FUNC_DECL:
            case STRUCT_DECL:
            case DEFINE:
                return GREEN;
            case BLOCK:
            case STRUCT_BODY:
            case ENUM_BODY:
                return CYAN;
            case DECL:
                return MAGENTA;
            default:
                return RED;
        }
    }

    void write(char c)
    {
        fputc(c, stream);
        col++;
        col += (c == '\t'? 8 - (col % 8): 0);
        col =  (c == '\n'? 0: col);
    }

    void write(const char *s)
    {
        for (size_t i = 0; s[i] != '\0'; i++)
            write(s[i]);
    }

    void write(Chunk x)
    {
        const char *data = x.data();
        const char *color = getColor(x);
        fputs(color, stream);
        for (uint32_t i = x.lo; i < x.hi; i++)
        {
            char c = data[i];
            if (c != '\n')
            {
                write(c);
                continue;
            }
            Loc pos   = (x.lb() + (i - x.lo));
            Loc start = pos - col;
            auto j = As.lower_bound(start);
            if (j != As.end() && j->first <= pos)
            {
                fputs(OFF, stream);
                for (; j != As.end() && j->first <= pos; ++j)
                {
                    while (col < 63)
                        write(' ');
                    fprintf(stream, " /* %s */", j->second.c_str());
                }
                fputs(color, stream);
            }
            write('\n');
        }
        fputs(OFF, stream);
    }
};

/*
 * Print a "gap" that has been sliced away.
 */
static void printGap(Writer &W, Chunk gap)
{
//    debug("%sGAP%s: \"%s\"\n", MAGENTA, OFF, gap.str().c_str());

    if (gap.size() <= option_gap)
    {
        W.write(gap);
        return;
    }

    const char *data = gap.data();
    uint32_t lo = gap.lo, hi = gap.hi;

    bool nl = false;
    uint32_t i = lo;
    for (; i < hi; i++)
    {
        if (data[i] == '\n')
        {
            nl = true;
            for (i++; i < hi && isspace(data[i]) && i != '\n'; i++)
                ;
            break;
        }
        if (!isspace(data[i]))
            break;
    }

    uint32_t j = hi-1;
    for (; j >= i; j--)
    {
        if (data[j] == '\n')
        {
            nl = true;
            j++;
            break;
        }
        if (!isspace(data[j]))
            break;
    }

    if (i >= j)
    {
        // Entire gap is whitespace == no snip
        W.write(gap);
        return;
    }

    uint32_t k = ++j;
    for (; k >= i; k--)
    {
        if (data[k] == '\n')
        {
            nl = true;
            k++;
            break;
        }
    }

    W.write(Chunk(gap, lo, i));
    if (!nl || k < i)
    {
        // No newline in gap:
        W.write("/*...*/");                 // inline snip
        W.write(Chunk(gap, j, hi));
    }
    else
    {
        // At least one newline in gap:
        W.write("/*...*/\n");               // multiline snip
        for (uint32_t i = k; i < hi; i++)
            W.write((isspace(data[i])? data[i]: ' '));
    }
}

/*
 * Count the number of tokens.
 */
static size_t countTokens(Chunk x)
{
    const char *data = x.data();
    size_t count = 0;
    for (size_t i = x.lo; i < x.hi; i++)
    {
        if (isspace(data[i]))
            continue;
        count++;
        for (; i < x.hi && (isalnum(data[i]) || data[i] == '_'); i++)
            ;
        if (i < x.hi && !isspace(data[i]))
            count++;
    }
    return count;
}

struct Printer
{
    FILE *stream;
    interval::Tree<Chunk, Loc> chunks;
    std::map<Loc, std::string> edits;

    Printer(FILE *stream) : stream(stream)
    {
        ;
    }

    bool push(const Chunk &c)
    {

        // Step (1): find all intersecting chunks:
        std::vector<Chunk> old;
        for (auto i = chunks.scan(c.lb(), c.ub()), iend = chunks.end();
                i != iend; ++i)
        {
            const auto &x = *i;
            if (x.lo == c.lo && x.hi == c.hi)
            {
                // The chunk has been previously added; so this is a NOP
                return false;
            }
            old.push_back(*i);
        }

        // Step (2): remove all intersecting chunks:
        for (const auto &x: old)
            chunks.erase(x);
        
        // Step (3): re-insert any partial chunk:
        for (const auto &x: old)
        {
            if (x.lo < c.lo)
            {
                Chunk y(x, x.lo, c.lo);
                chunks.insert(y);
            }
            if (x.hi > c.hi)
            {
                Chunk y(x, c.hi, x.hi);
                chunks.insert(y);
            }
        }

        // Step (4) insert c:
        chunks.insert(c);
        return true;
    }
    bool push(const Chunk &c, uint32_t lo, uint32_t hi)
    {
        if (hi <= lo)
            return true;
        Chunk d(c, lo, hi);
        bool trivial = true;
        for (size_t i = 0; trivial && i < d.size(); i++)
            trivial = trivial && isspace(d[i]);
        if (trivial)
            return true;
        return push(d);
    }
    void edit(const Chunk &c, const char *str)
    {
        Chunk d(c, c.lo, c.hi, EDIT);
        push(d);
        edits.emplace(d.lb(), str);
    }

    bool contains(const Chunk &c)
    {
        return chunks.contains(c.lb(), c.ub());
    }

    /*
     * Print to file.
     */
    void print(const Annotations &As) const
    {
        if (chunks.size() == 0)
            fputs("/* no code */\n", stream);
        Writer W(stream, As);

        std::vector<const File *> files;
        for (auto i = chunks.begin(), iend = chunks.end();
                i != iend; )
        {
            const File &file = (*i).lb().file();
            files.push_back(&file);
            i = chunks.scan(file.ub(), Loc::max());
        }

        for (auto i = files.rbegin(), iend = files.rend();
                i != iend; ++i)
        {
            const auto *file = *i;
            W.write("\n\n/* FILE: ");
            const char *base = getBasename(file->path);
            W.write(base);
            xfree((void *)base);
            W.write(" */\n");
            Loc pos = file->lb();
            for (auto j = chunks.scan(file->lb(), file->ub()),
                    jend = chunks.end(); j != jend; ++j)
            {
                const auto &c = *j;
                if (pos < c.lb())
                    printGap(W, Chunk(c, pos.pos, c.lo, GAP));
                auto k = edits.find(c.lb());
                if (k != edits.end())
                    W.write(k->second.c_str());
                else
                    W.write(c);
                pos = c.ub();
            }
        }
    }

    /*
     * Test if any part of a file is printed.
     */
    bool isPrinted(const File &file) const
    {
        auto i = chunks.scan(file.lb(), file.ub());
        return (i != chunks.end());
    }

    /*
     * Get the total token count.
     */
    size_t getTokenCount(void) const
    {
        size_t count = 0;
        for (const auto &x: chunks)
            count += countTokens(x);
        return count;
    }
};

/*
 * Build useful mappings
 */
static void buildInfo(void)
{
    for (const auto &entry: ITEMS)
    {
        const NodePtr &node = entry.second;
        switch (node->kind)
        {
            case STRUCT_DECL:
            {
                const Struct &s = dynamic_cast<Struct &>(*node);
                auto i = s.getBody();
                if (i == s.end())
                    break;
                for (const auto &child: **i)
                {
                    if (child->kind != DECL)
                        continue;
                    const Decl &decl = dynamic_cast<Decl &>(*child);
                    for (const auto &v: decl.vars)
                        FIELDS.insert({v.first, &s});
                }
                break;
            }
            case ENUM_DECL:
            {
                const Enum &e = dynamic_cast<Enum &>(*node);
                auto i = e.getBody();
                if (i == e.end())
                    break;
                for (const auto &child: **i)
                {
                    if (child->kind != ENUM_ITEM)
                        continue;
                    const EnumItem &item = dynamic_cast<EnumItem &>(*child);
                    ENUMS.insert({item.name, &e});
                }
                break;
            }
            case TYPEDEF:
            {
                const Typedef &t = dynamic_cast<Typedef &>(*node);
                for (const auto &name: t.names)
                    TYPES.insert({name, &t});
                switch (t.type->kind)
                {
                    case STRUCT_DECL:
                    {
                        const Struct &s = dynamic_cast<Struct &>(*t.type);
                        auto i = s.getBody();
                        if (i == s.end())
                            break;
                        for (const auto &child: **i)
                        {
                            if (child->kind != DECL)
                                continue;
                            const Decl &decl = dynamic_cast<Decl &>(*child);
                            for (const auto &v: decl.vars)
                                FIELDS.insert({v.first, &t});
                        }
                        break;
                    }
                    case ENUM_DECL:
                    {
                        const Enum &e = dynamic_cast<Enum &>(*t.type);
                        auto i = e.getBody();
                        if (i == e.end())
                            break;
                        for (const auto &child: **i)
                        {
                            if (child->kind != ENUM_ITEM)
                                continue;
                            const EnumItem &item = dynamic_cast<EnumItem &>(*child);
                            ENUMS.insert({item.name, &t});
                        }
                        break;
                    }
                    default:
                        break;
                }
                break;
            }
            case DECL:
            {
                const Decl &d = dynamic_cast<Decl &>(*node);
                for (const auto &entry: d.vars)
                    GLOBALS.insert({entry.first, &d});
                break;
            }
            default:
                break;
        }
    }
}

/*
 * Build the set of variable declarations for the given AST.
 */
static void buildVars(const NodePtr &ast, uint32_t lo, uint32_t hi, Vars &Vs)
{
    if (lo >= hi)
        return;
    switch (ast->kind)
    {
        case DECL:
        {
            const Decl &decl = dynamic_cast<Decl &>(*ast);
            for (const auto &entry: decl.vars)
            {
                Chunk x = entry.first;
                Vs.insert(x, decl, lo, hi); 
            }
            break;
        }
        case IF_STMT:
        {
            auto i = ast->begin();
            buildVars(i[0], ast->lo, ast->hi, Vs);
            buildVars(i[1], i[1]->lo, i[1]->hi, Vs);
            buildVars(i[2], i[2]->lo, i[2]->hi, Vs);
            return;
        }
        case EXPR:
            Vs.addUse(ast);
            return;
        default:
            break;
    }
    for (auto &child: *ast)
        buildVars(child, child->lo, hi, Vs);
}

/*
 * Print the "body" to ensure control-flow is rendered correctly.
 */
static void printBody(Printer &P, const NodePtr &ast)
{
    switch (ast->kind)
    {
        case BLOCK: case STRUCT_BODY: case ENUM_BODY:
        {
            auto i = ast->begin(), iend = ast->end();
            if (i == iend)
            {
                P.push(*ast);
                return;
            }
            P.push(*ast, ast->lo, (*i)->lo);
            auto j = i;
            for (++i; i != iend; ++i)
                j = i;
            P.push(*ast, (*j)->hi, ast->hi);
            return;
        }
        case BREAK_STMT:
        case CONTINUE_STMT:
        case GOTO_STMT:
            // Print simple blocks:
            P.push(*ast, ast->lo, ast->hi);
            return;
        case EMPTY:
            return;
        default:
        {
            auto i = ast->begin(), iend = ast->end();
            if (i != iend)
            {
                // Find right-most child:
                for (auto j = i; j != iend; ++j)
                    i = j;
            }
            if (i != iend)
            {
                const NodePtr &child = *i;
                if (child->hi == ast->hi)
                {
                    printBody(P, child);
                    return;
                }
            }
            // No right-most child = attempt to find terminating ";"
            const char *data = ast->data();
            for (uint32_t i = ast->hi-1; i >= ast->lo; i--)
            {
                if (data[i] == ';')
                {
                    P.push(*ast, i, i+1);
                    return;
                }
            }
            // Give up:
            return;
        }
    }
};

/*
 * Print comments.
 */
static void printComments(Printer &P, const NodePtr &ast,
    uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return;
    const char *data = ast->data();
    std::vector<Chunk> comments;
    for (const auto &child: *ast)
    {
        if (comments.size() > 0)
        {
            const auto &comment = comments.back();
            bool ok = true;
            int nl = 0;
            for (uint32_t i = comment.hi; ok && i < child->lo; i++)
            {
                nl += (data[i] == '\n');
                ok = isspace(data[i]) && nl <= 1;
            }
            if (!ok)
                comments.clear();
        }
        if (intersects(child, lo, hi))
        {
            for (const auto &comment: comments)
                P.push(comment);
            comments.clear();
        }
        else if (child->hi <= lo && child->kind == COMMENT)
            comments.push_back(*child);
        else if (child->lo >= hi && child->kind == COMMENT)
        {
            bool ok = true;
            for (uint32_t i = hi; ok && i < child->lo; i++)
                ok = isspace(data[i]) && data[i] != '\n';
            if (!ok)
                return;
            P.push(*child);
            hi = child->hi;
        }
    }
}

/*
 * Print top-level item comments.
 */
static void printItemComments(Printer &P, const Node &item)
{
    const File &file = item.file();
    unsigned lineno = file.lineno(item.lo);
    Loc ub = file.pos(lineno);
    while (true)
    {
        lineno--;
        if (lineno == 0)
            return;
        Loc lb = file.pos(lineno);
        std::vector<Chunk> comments;
        for (auto i = SCOPES.scan(lb, ub), iend = SCOPES.end(); i != iend; ++i)
        {
            const auto &node = (*i).node;
            if (node->kind != COMMENT)
                return;
            comments.push_back(*node);
        }
        if (comments.size() == 0)
            return;
        for (const auto &comment: comments)
            P.push(comment);
    }
}

/*
 * Print a location and relevant context.
 */
static void print(Printer &P, const NodePtr &ast, uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return;
    if (P.contains(*ast))
        return;

    // Print all children:
    for (auto &child: *ast)
        print(P, child, lo, hi);
    printComments(P, ast, lo, hi);

    // Print all non-child fragments:
    uint32_t lb = ast->lo;
    auto i = ast->begin(), iend = ast->end();
    for (; i != iend; ++i)
    {
        const NodePtr &child = *i;
        P.push(*ast, lb, child->lo);
        lb = child->hi;
    }
    P.push(*ast, lb, ast->hi);

    // Print body terminators:
    auto j = ast->getBody();
    if (j != iend)
    {
        const NodePtr &body = *j;
        printBody(P, body);
    }
    else if (ast->kind == IF_STMT)
    {
        auto i = ast->begin();
        printBody(P, i[1]);
        printBody(P, i[2]);
    }

    // Include any conditional context:
    i = ast->getCond();
    if (i != iend)
    {
        const NodePtr &cond = *i;
        print(P, cond, cond->lo, cond->hi);
    }
}

/*
 * Print a struct and relevant fields.
 */
static void printStruct(Printer &P, const std::set<Chunk> &Fs,
    const Node &node)
{
    const Struct &s = dynamic_cast<const Struct &>(node);
    auto j = s.getBody();
    const NodePtr &body = *j;
    P.push(s, s.lo, body->lo);
    P.push(s, body->hi, s.hi);
    printBody(P, body);
    for (const auto &child: *body)
    {
        if (child->kind != DECL)
            continue;
        const Decl &decl = dynamic_cast<const Decl &>(*child);
        bool found = false;
        for (const auto &entry: decl.vars)
        {
            found = (Fs.find(entry.first) != Fs.end());
            if (found)
                break;
        }
        if (found)
        {
            P.push(decl);
            printComments(P, body, decl.lo, decl.hi);
        }
    }
}

/*
 * Print an number and relevant items.
 */
static void printEnum(Printer &P, const std::set<Chunk> &Ns,
    const Node &node)
{
    const Enum &e = dynamic_cast<const Enum &>(node);
    auto j = e.getBody();
    const NodePtr &body = *j;
    P.push(e, e.lo, body->lo);
    P.push(e, body->hi, e.hi);
    printBody(P, body);
    for (const auto &child: *body)
    {
        if (child->kind != ENUM_ITEM)
            continue;
        const EnumItem &item = dynamic_cast<const EnumItem &>(*child);
        if (Ns.find(item.name) == Ns.end())
            continue;
        P.push(item);
        printComments(P, body, item.lo, item.hi);
    }
}

/*
 * Print a typedef and relevant fields.
 */
static void printTypedef(Printer &P, const std::set<Chunk> &Ns,
    const std::set<Chunk> &Fs, const Node &node)
{
    const Typedef &d = dynamic_cast<const Typedef &>(node);
    P.push(d, d.lo, d.type->lo);
    P.push(d, d.type->hi, d.hi);
    switch (d.type->kind)
    {
        case STRUCT_DECL:
            printStruct(P, Fs, *d.type);
            break;
        case ENUM_DECL:
            printEnum(P, Ns, *d.type);
            break;
        default:
            P.push(*d.type);
            break;
    }
}

/*
 * Print all relevant #includes.
 */
static void printIncludes(Printer &P)
{
    for (const auto &entry: FILES)
    {
        const File &file = entry.second;
        if (!P.isPrinted(file))
            continue;
        for (auto i = SCOPES.scan(file.lb(), file.ub()), iend = SCOPES.end();
                i != iend; ++i)
        {
            const NodePtr &node = (*i).node;
            if (node->kind != INCLUDE)
                continue;
            const Include &inc = dynamic_cast<const Include &>(*node);
            Chunk path = getIncludePath(inc.path);
            if (path.empty())
                continue;
            std::vector<const char *> candidates;
            resolvePath(path.str().c_str(), candidates);
            bool found = false;
            for (const auto *candidate: candidates)
            {
                auto j = FILES.find(candidate);
                if (j == FILES.end())
                    continue;
                found = P.isPrinted(j->second);
                if (found)
                    break;
            }
            if (found)
                P.push(inc);
        }
    }
}

/*
 * Print all locations using the given var.
 */
static void printVar(Printer &P, const Vars &Vs, const NodePtr &root,
    const Var *v, std::set<Chunk> &Ts)
{
#if 0
    auto k = Vs.v2e.find(v);
    if (k == Vs.v2e.end())
        return;
    auto &es = k->second;
    for (const auto *e: es)
        print(P, Vs, root, e->lo, e->hi);
#endif
    P.push(v->decl);
    for (const auto &t: v->decl.types)
        Ts.insert(t);
}

/*
 * Slicing algorithm.
 */
static void slice(Printer &P, const Vars &Vs, const NodePtr &root, 
    const NodePtr &ast, uint32_t lo, uint32_t hi, std::set<Chunk> &Ns,
    std::set<Chunk> &Ts, std::set<Chunk> &Fs)
{
    if (!intersects(ast, lo, hi))
        return;
    print(P, root, lo, hi);
    for (auto &child: *ast)
        slice(P, Vs, root, child, lo, hi, Ns, Ts, Fs);
    printComments(P, ast, lo, hi);

    switch (ast->kind)
    {
        case EXPR:
        {
            const Expr &expr = dynamic_cast<Expr &>(*ast);
            for (const auto &n: expr.names)
                Ns.insert(n);
            for (const auto &t: expr.types)
                Ts.insert(t);
            for (const auto &f: expr.fields)
                Fs.insert(f);
            auto j = Vs.e2v.find(&expr);
            if (j == Vs.e2v.end())
                return;
            auto &vs = j->second;
            for (const auto *v: vs)
                printVar(P, Vs, root, v, Ts);
            return;
        }
        case DECL:
        {
            const Decl &decl = dynamic_cast<Decl &>(*ast);
            for (const auto &t: decl.types)
                Ts.insert(t);
            auto j = Vs.d2v.find(&decl);
            if (j == Vs.d2v.end())
                return;
            auto &vs = j->second;
            for (const auto *v: vs)
                printVar(P, Vs, root, v, Ts);
            return;
        }
        default:
            return;
    }
}

/*
 * Determine if the given range points to code or not.
 */
static bool isReturn(const NodePtr &ast, uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return false;
    switch (ast->kind)
    {
        case RETURN_STMT:
            return true;
        default:
            for (const auto &child: *ast)
                if (isReturn(child, lo, hi))
                    return true;
            return false;
    }
}

/*
 * Determine if the code is data-flow dependent.
 */
static bool isLive(const Vars &Vs, const NodePtr &ast,
    uint32_t lo, uint32_t hi, std::set<const Var *> &Ls,
    bool cond_0 = false, bool live_0 = false)
{
    if (!intersects(ast, lo, hi))
        return live_0;

    bool live = live_0;
    switch (ast->kind)
    {
        case EXPR:
        {
            const Expr &expr = dynamic_cast<Expr &>(*ast);
            std::set<const Var *> vs;
            Vs.getAll(expr, vs);
            for (const auto *v: vs)
            {
                // This expression is live if:
                // (1) It writes to a variable of interest
                //     (i.e., there variable of interest is an lval); or
                // (2) It reads from a variable of interest and this is a
                //     condition
                live = live ||
                    ((cond_0? true:
                      std::binary_search(expr.lvals.begin(), expr.lvals.end(), v->x)) &&
                     Ls.find(v) != Ls.end());
            }
            if (live)
            {
                for (const auto *v: vs)
                    Ls.insert(v);
            }
            break;
        }
        case DECL:
        {
            // TODO: fine-grained decl handling
            const Decl &decl = dynamic_cast<Decl &>(*ast);
            for (const auto *v: Vs.get(decl))
                live = live || (Ls.find(v) != Ls.end());
            if (live)
            {
                for (const auto &child: decl)
                {
                    if (child->kind != EXPR)
                        continue;
                    const Expr &expr = dynamic_cast<Expr &>(*child);
                    std::set<const Var *> vs;
                    Vs.getAll(expr, vs);
                    for (const auto *v: vs)
                        Ls.insert(v);
                }
            }
            return live;
        }
        default:
            break;
    }
    auto j = ast->getCond();
    for (auto i = ast->begin(), iend = ast->end(); i != iend; ++i)
    {
        const auto &child = *i;
        bool cond = cond_0 || (i == j);
        bool r = isLive(Vs, child, lo, hi, Ls, cond, live_0);
        live = (live || r);
    }
    return live;
}

struct Branch
{
    const NodePtr &node;
    const int idx;

    Branch(const NodePtr &node, int idx) :
        node(node), idx(idx)
    {
        ;
    }

};

/*
 * Checks if a block intersects the given range, excluding the {...}
 */
static bool blockIntersects(const NodePtr &block, uint32_t lo, uint32_t hi)
{
    switch (block->kind)
    {
        case EMPTY:
            return false;
        case BLOCK:
            for (const auto &child: *block)
            {
                if (intersects(child, lo, hi))
                    return true;
            }
            return false;
        default:
            return intersects(block, lo, hi);
    }
}
static void caseIntersects(const NodePtr &body, uint32_t lo, uint32_t hi,
    int &idx, std::vector<int> &idxs)
{
    switch (body->kind)
    {
        case BLOCK:
            if (!intersects(body, lo, hi))
                return;
            for (const auto &child: *body)
                caseIntersects(child, lo, hi, idx, idxs);
            break;
        case CASE_STMT: case DEFAULT_STMT:
        {
            bool hit = false;
            idx++;
            if (!intersects(body, lo, hi))
                return;
            int idx_0 = idx;
            for (const auto &child: *body)
            {
                switch (child->kind)
                {
                    case CASE_STMT: case DEFAULT_STMT:
                        caseIntersects(child, lo, hi, idx, idxs);
                        break;
                    default:
                        hit = hit || intersects(child, lo, hi);
                        break;
                }
            }
            if (hit)
                idxs.push_back(idx_0);
            break;
        }
    }
}
static uint64_t getCaseMask(const NodePtr &body, int &idx)
{
    uint64_t mask = 0x0;
    switch (body->kind)
    {
        case BLOCK:
            for (const auto &child: *body)
                mask |= getCaseMask(child, idx);
            break;
        case CASE_STMT: case DEFAULT_STMT:
            mask |= (1ull << idx);
            idx++;
            for (const auto &child: *body)
            {
                switch (child->kind)
                {
                    case CASE_STMT: case DEFAULT_STMT:
                        mask |= getCaseMask(child, idx);
                        break;
                }
            }
            break;
    }
    return mask;
}

/*
 * Gets all branches for the given range.
 */
static void getBranches(std::vector<Branch> &Bs, const NodePtr &ast,
    uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return;
    for (const auto &child: *ast)
        getBranches(Bs, child, lo, hi);
    switch (ast->kind)
    {
        case IF_STMT:
        {
            const IfThenElse &ITE = dynamic_cast<IfThenElse &>(*ast);
            if (intersects(ITE.child[IfThenElse::COND], lo, hi))
                Bs.emplace_back(ast, IfThenElse::COND);
            if (blockIntersects(ITE.child[IfThenElse::THEN], lo, hi))
                Bs.emplace_back(ast, IfThenElse::THEN);
            if (blockIntersects(ITE.child[IfThenElse::ELSE], lo, hi))
                Bs.emplace_back(ast, IfThenElse::ELSE);
            break;
        }
        case SWITCH_STMT:
        {
            const Switch &Sw = dynamic_cast<Switch &>(*ast);
            if (intersects(Sw.child[Switch::COND], lo, hi))
                Bs.emplace_back(ast, Switch::COND);
            const NodePtr &body = Sw.child[Switch::BODY];
            int idx = 0;
            std::vector<int> idxs;
            caseIntersects(body, lo, hi, idx, idxs);
            for (auto idx: idxs)
                Bs.emplace_back(ast, idx);
            break;
        }
        default:
            break;
    }
}

/*
 * Gets the inner-most branch.
 */
static const Node *getBranch(const NodePtr &ast, uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return nullptr;
    for (const auto &child: *ast)
    {
        const auto *branch = getBranch(child, lo, hi);
        if (branch != nullptr)
            return branch;
    }
    switch (ast->kind)
    {
        case IF_STMT:
        {
            const IfThenElse &ITE = dynamic_cast<IfThenElse &>(*ast);
            return (blockIntersects(ITE.child[IfThenElse::COND], lo, hi)?
                &ITE: nullptr);
        }
        case SWITCH_STMT:
        {
            const Switch &Sw = dynamic_cast<Switch &>(*ast);
            return (blockIntersects(Sw.child[Switch::COND], lo, hi)?
                &Sw: nullptr);
        }
        default:
            return nullptr;
    }
}

/*
 * Generate switch (c) {...} negative assertion.
 */
static void getCaseAssert(const NodePtr &body, int &idx, bool &seen,
    uint64_t mask, const std::string &x, std::string &check)
{
    switch (body->kind)
    {
        case BLOCK:
            for (const auto &child: *body)
                getCaseAssert(child, idx, seen, mask, x, check);
            break;
        case CASE_STMT: case DEFAULT_STMT:
        {
            bool hit = ((mask & (1ull << idx)) != 0);
            idx++;
            if (!hit && body->kind == CASE_STMT)
            {
                const Case &Cs = dynamic_cast<const Case &>(*body);
                if (seen)
                    check += "||";
                seen = true;
                check += x;
                check += "==(";
                check += Cs.child[Case::VAL]->str();
                check += ')';
            }
            for (const auto &child: *body)
            {
                switch (child->kind)
                {
                    case CASE_STMT: case DEFAULT_STMT:
                        getCaseAssert(child, idx, seen, mask, x, check);
                        break;
                    default:
                        break;
                }
            }
            break;
        }
    }
}
static void getSwitchAssert(const Switch &Sw, uint64_t mask,
    std::string &check)
{
    std::string x(Sw.child[Switch::COND]->str());
	check += "assert(";
    int idx = 0;
    bool seen = false;
    getCaseAssert(Sw.child[Switch::BODY], idx, seen, mask, x, check);
    if (!seen)
        error("all switch-cases are already covered");
    check += ");    /* BRANCH LOCATION */";
}

/*
 * Set the variables in the expression as live.
 */
static void setLive(const Vars &Vs, const NodePtr &ast,
    uint32_t lo, uint32_t hi, std::set<const Var *> &Ls)
{
    if (!intersects(ast, lo, hi))
        return;
    switch (ast->kind)
    {
        case EXPR:
        {
            const Expr &expr = dynamic_cast<Expr &>(*ast);
            for (const auto *v: Vs.get(expr))
            {
                debug("%sLIVE%s: %s\n", YELLOW, OFF, v->x.str().c_str());
                Ls.insert(v);
            }
            break;
        }
        case DECL:
        {
            const Decl &decl = dynamic_cast<Decl &>(*ast);
            for (const auto *v: Vs.get(decl))
            {
                debug("%sLIVE%s: %s\n", BLUE, OFF, v->x.str().c_str());
                Ls.insert(v);
            }
            break;
        }
        default:
            break;
    }
    for (auto &child: *ast)
        setLive(Vs, child, lo, hi, Ls);
}

/*
 * Find the matching call-expression.
 */
static const Call *getCall(const NodePtr &ast, uint32_t lo, uint32_t hi)
{
    if (!intersects(ast, lo, hi))
        return nullptr;
    switch (ast->kind)
    {
        case CALL:
            break;
        default:
            for (auto &child: *ast)
            {
                const auto *r = getCall(child, lo, hi);
                if (r != nullptr) return r;
            }
            return nullptr;
    }
    const Call &call = dynamic_cast<Call &>(*ast);
    return &call;
}

/*
 * Load a file.
 */
static const File &loadFile(const char *path, std::vector<Chunk> &includes)
{
    auto j = FILES.find(path);
    if (j != FILES.end())
        return j->second;

    struct stat buf;
    if (stat(path, &buf) < 0)
        error("failed to stat file \"%s\": %s", path, strerror(errno));
    size_t size = buf.st_size;
    
    const char *data = readFile(path, size);
    
    std::vector<uint32_t> linev;
    linev.push_back(0);
    linev.push_back(0);
    for (size_t i = 0; i < size; i++)
    {
        if (data[i] == '\n')
            linev.push_back(i+1);
    }
    linev.push_back(size);
    size_t linesz = linev.size() * sizeof(uint32_t);
    uint32_t *lines = (uint32_t *)xmalloc(linesz);
    memcpy(lines, linev.data(), linesz);

    auto i = FILES.emplace(std::piecewise_construct,
        std::forward_as_tuple(path),
        std::forward_as_tuple(path, data, size, lines, linev.size()));
    debug("LOAD %s%s%s\n", YELLOW, path, OFF);

    const File &file = i.first->second;
    parseFile(file, includes);
 
    return file;
}

/*
 * Load a file.
 */
static const File *loadFile(const char *path, size_t max = 1)
{
    const File *file = nullptr;
    std::vector<const char *> candidates;
    resolvePath(path, candidates);
    if (candidates.size() == 0)
        warning("failed to find any candidate for path \"%s\"", path);
    if (candidates.size() > max)
    {
        std::string paths;
        for (const auto *candidate: candidates)
        {
            paths += "\n\t";
            paths += candidate;
        }
        error("filename \"%s\" is ambigious; could be:%s%s%s",
            path, YELLOW, paths.c_str(), OFF);
    }
    for (const auto *candidate: candidates)
    {
        std::vector<Chunk> includes;
        file = &loadFile(candidate, includes);
        for (const auto &path: includes)
            (void)loadFile(path.str().c_str(), SIZE_MAX);
    }
    return file;
}

/*
 * Parse a location.
 */
static Loc loadLoc(const char *path, unsigned line)
{
    const File *file = loadFile(path);
    if (file == nullptr)
        error("failed to find file \"%s\" for location \"%s:%u\"", path,
            path, line);
    return file->pos(line);
}

/*
 * Annotate a location.
 */
static void annotate(Annotations &As, Loc loc, const char *msg, ...)
{
#if 0
    va_list ap;
    va_start(ap, msg);
    char buf[100];
    int r = vsnprintf(buf, sizeof(buf)-1, msg, ap);
    va_end(ap);
    if (r < 0 || (size_t)r >= sizeof(buf)-1)
        return;
    As.insert({loc, buf});
#endif
}

/*
 * Tool command.
 */
struct Command
{
    const int16_t window;
    const char * const label;
    const char * const loc;

    Command(int16_t window, const char *label, const char *loc) :
        window(window), label(label == nullptr? loc: label), loc(loc)
    {
        ;
    }
};

/*
 * Print additional context.
 */
static void printContext(Printer &P, Annotations &As,
    std::set<Chunk> &Ns, std::set<Chunk> &Ts, std::set<Chunk> &Fs,
    bool comments = false)
{
    buildInfo();

    /*
     * Expand macro pass.
     */
    std::vector<Chunk> Tmp;
    for (const auto &n: Ns)
    {
        for (auto i = ITEMS.find(n), iend = ITEMS.end();
                i != iend && i->first == n; ++i)
        {
            NodePtr &node = i->second;
            if (node->kind != DEFINE)
                continue;
            P.push(*node);
            annotate(As, node->ub(), "name %s", n.str().c_str());
            
            const Define &d = dynamic_cast<const Define &>(*node);
            for (const auto &n: d.names)
            {
                // Marcos are not parsed like expressions, so we try to guess
                // what each name means.
                int f = (int)(FIELDS.find(n)  != FIELDS.end());
                int t = (int)(TYPES.find(n)   != TYPES.end());
                int m = (int)(ENUMS.find(n)   != ENUMS.end() ||
                              GLOBALS.find(n) != GLOBALS.end());
                if (f + t + m != 1)
                    continue;   // Unknown or ambigious
                if (f) Fs.insert(n);
                if (t) Ts.insert(n);
                if (m) Tmp.push_back(n);
            }
        }
    }
    for (const auto &n: Tmp)
        Ns.insert(n);

    for (const auto &f: Fs)
    {
        auto i = FIELDS.find(f);
        if (i == FIELDS.end())
            continue;           // Unknown field
        const Node *n = i->second;
        ++i;
        if (i == FIELDS.end() || i->first != f)
        {
            // Field is unique to struct
            switch (n->kind)
            {
                case STRUCT_DECL:
                    Ts.insert(dynamic_cast<const Struct *>(n)->name);
                    break;
                case TYPEDEF:
                {
                    const Typedef *t = dynamic_cast<const Typedef *>(n);
                    for (const auto &name: t->names)
                        Ts.insert(name);
                    break;
                }
                default:
                    break;
            }
        }
    }
    for (const auto &t: Ts)
    {
        for (auto i = ITEMS.find(t), iend = ITEMS.end();
                i != iend && i->first == t; ++i)
        {
            NodePtr &node = i->second;
            switch (node->kind)
            {
                case STRUCT_DECL:
                {
                    printStruct(P, Fs, *node);
                    if (comments)
                        printItemComments(P, *node);
                    annotate(As, node->ub(), "type %s", t.str().c_str());
                    break;
                }
                case ENUM_DECL:
                {
                    printEnum(P, Ns, *node);
                    if (comments)
                        printItemComments(P, *node);
                    annotate(As, node->ub(), "type %s", t.str().c_str());
                    break;
                }
                case DEFINE:
                {
                    P.push(*node);
                    annotate(As, node->ub(), "type %s", t.str().c_str());
                    break;
                }
                default:
                    break;
            }
        }
        for (auto i = TYPES.find(t), iend = TYPES.end();
                i != iend && i->first == t; ++i)
        {
            const Typedef *d = i->second;
            printTypedef(P, Ns, Fs, *d);
            if (comments)
                printItemComments(P, *d);
            annotate(As, d->ub(), "type %s", t.str().c_str());
        }
    }
    for (const auto &n: Ns)
    {
        for (auto i = ITEMS.find(n), iend = ITEMS.end();
                i != iend && i->first == n; ++i)
        {
            NodePtr &node = i->second;
            switch (node->kind)
            {
                case FUNC_DECL:
                {
                    const Func &f = dynamic_cast<const Func &>(*node);
                    const NodePtr &body = *f.getBody();
                    P.push(f, f.lo, body->lo);
                    printBody(P, body);
                    annotate(As, node->ub(), "name %s", n.str().c_str());
                    break;
                }
#if 0
                case DEFINE:
                    P.push(*node);
                    annotate(As, node->ub(), "name %s", n.str().c_str());
                    break;
#endif
                default:
                    break;
            }
        }
        for (auto i = ENUMS.find(n), iend = ENUMS.end();
                i != iend && i->first == n; ++i)
        {
            const Node *node = i->second;
            switch (node->kind)
            {
                case ENUM_DECL:
                    printEnum(P, Ns, *node);
                    break;
                case TYPEDEF:
                    printTypedef(P, Ns, Fs, *node);
                    break;
                default:
                    continue;
            }
            if (comments)
                printItemComments(P, *node);
            annotate(As, node->ub(), "name %s", n.str().c_str());
        }
        for (auto i = GLOBALS.find(n), iend = GLOBALS.end();
                i != iend && i->first == n; ++i)
        {
            const Decl *d = i->second;
            P.push(*d);
            annotate(As, d->ub(), "name %s", n.str().c_str());
        }
    }
    printIncludes(P);
}

/*
 * Parse a location.
 */
static bool parseLoc(const char *loc, const char **file = nullptr,
    unsigned *line = nullptr)
{
    int last = -1, i;
    for (i = 0; loc[i] != '\0'; i++)
        last = (loc[i] == ':'? i: last);
    if (last <= 0)
        return false;
    unsigned lineno = 0;
    bool ok = true;
    for (i = last + 1; ok && loc[i] != '\0'; i++)
    {
        ok = ok && isdigit(loc[i]);
        lineno = 10 * lineno + (loc[i] - '0');
    }
    ok = ok && (lineno != 0);
    if (!ok)
        return false;

    char buf[PATH_MAX];
    if ((size_t)last >= sizeof(buf)-1)
        return false;
    memcpy(buf, loc, last);
    buf[last] = '\0';

    static std::set<const char *, CStrCmp> cache;
    auto j = cache.find(buf);
    if (j == cache.end())
    {
        const char *str = xstrdup(buf);
        j = cache.insert(str).first;
    }
    if (file != nullptr)
        *file = *j;
    if (line != nullptr)
        *line = lineno;
    return true;
}

/*
 * Parse a trace file.
 */
enum Event
{
    EXE,
    CLL,
    RET
};
struct ENTRY
{
    const char *file;
    int line;
    int thread;
    bool target;
    Event event;
};
typedef std::deque<ENTRY> TRACE;
static void parseTrace(const char *filename, const char *target,
    const char *end, TRACE &T)
{
    FILE *stream = fopen(filename, "r");
    if (stream == NULL)
        error("failed to open file \"%s\" for reading: %s",
            filename, strerror(errno));
    char e[4], loc[PATH_MAX + 32];
    int thread;
    bool done = false, seen = false;
    while (fscanf(stream, " %4s #%d %" STR(PATH_MAX) "s",
            e, &thread, loc) == 3)
    {
        Event event;
        if (strcmp(e, "EXE") == 0)
            event = EXE;
        else if (strcmp(e, "CLL") == 0)
            event = CLL;
        else if (strcmp(e, "RET") == 0)
            event = RET;
        else
            error("failed to parse trace \"%s\"; unknown event type \"%s\"",
                filename, e);
        const char *file;
        unsigned line;
        if (!parseLoc(loc, &file, &line))
            error("failed to parse trace \"%s\"; invalid location \"%s\"",
                filename, loc);
        ENTRY entry = {file, (int)line, thread, false, event};
        if (!done)
        {
            if (!seen && strcmp(loc, target) == 0)
            {
                seen = true;
                entry.target = true;
            }
            T.push_front(entry);
        }
        done = done || (strcmp(loc, end) == 0);
    }
    char c;
    while (isspace(c = getc(stream)) && c != EOF)
        ;
    if (!feof(stream))
        error("failed to parse trace \"%s\"; invalid format", filename);
    fclose(stream);
    T.shrink_to_fit();
    if (!seen && T.size() > 0)
        T.back().target = true;
}

/*
 * Configuration.
 */
enum CommandKind : int8_t
{
    COMMAND_TRACE,
    COMMAND_FLIP_BRANCH,
    COMMAND_GET_BRANCH,
};
struct Config
{
    CommandKind cmd;        // Command
    bool context;           // Print context?
    int window;             // Window size
    size_t tokens;          // Max tokens
    uint64_t mask;          // Coverage mask
    bool comments;          // Print comments?
    struct
    {
        const char *crash;  // Crash label
        const char *fix;    // Fix label
    } label;
    const char *output;     // Output filename
};

struct Taken
{
    const NodePtr &node;
    uint64_t mask;
};
#define BRANCH_UNKNOWN      0x0
#define BRANCH_TRUE         0x1
#define BRANCH_FALSE        0x2
#define BRANCH_BOTH         (BRANCH_TRUE | BRANCH_FALSE)
typedef std::map<Loc, Taken> Branches;
static void insertBranch(Branches &Bs, Loc loc, const NodePtr &node, uint64_t b)
{
    auto i = Bs.find(loc);
    if (i != Bs.end())
        i->second.mask |= b;
    else
    {
        Taken T = {node, b};
        Bs.insert({loc, T});
    }
}
static uint64_t getBranchMask(const Branches &Bs, Loc loc)
{
    auto i = Bs.find(loc);
    if (i == Bs.end())
        return 0x0;
    else
        return i->second.mask;
}

/*
 * Summerize a trace.
 */
static void summarizeTrace(const Config &config, const TRACE &T)
{
    auto getLine = [](const ENTRY &E, int offset = 0) -> Chunk
    {
        Loc loc = loadLoc(E.file, E.line + offset);
        const File &file = loc.file();
        int line = loc.lineno();
        Loc end = file.pos(line+1);
        return Chunk(file, loc.pos, end.pos, LINE);
    };
    auto getFunc = [](const Chunk &line) -> const Func *
    {
        // We implicitly assume one function per line.
        auto i = SCOPES.scan(line.lb(), line.ub());
        if (i == SCOPES.end()) return nullptr;
        const NodePtr &node = (*i).node;
        if (node->kind != FUNC_DECL) return nullptr;
        const Func &f = dynamic_cast<const Func &>(*node);
        return &f;
    };

    FILE *out = stdout;
    if (strcmp(config.output, "-") != 0)
    {
        out = fopen(config.output, "w");
        if (out == nullptr)
            error("failed to open output file \"%s\" for writing: %s",
                config.output, strerror(errno));
    }
    Annotations As;
    Printer P(out);

    Branches Bs;
    std::set<Chunk> Ns, Ts, Fs;
    std::set<const Var *> Ls;           // Live variables-of-interest
    for (auto i = T.begin(), iend = T.end(); i != iend; ++i)
    {
        const auto &E = *i;
        Chunk line = getLine(E);
        const auto *r = getFunc(line);
        if (r == nullptr) continue;
        const Func &f = *r;
        f.analyze();
        Vars *Vs = &f.vars;

        // For debugging:
        std::string l;
        {
            const char *data = line.data();
            uint32_t j = line.hi-1;
            for (; j >= line.lo && isspace(data[j]); j--)
                ;
            uint32_t i = line.lo;
            for (; i < line.hi && isspace(data[i]); i++)
                ;
            for (uint32_t k = i; k < j; k++)
            {
                if (data[k] == '\n')
                    l += "\\n";
                else
                    l += data[k];
            }
        }

        // Collect branch information:
        std::vector<Branch> branches;
        const NodePtr &body = *f.getBody();
        getBranches(branches, body, line.lo, line.hi);
        for (const auto &b: branches)
        {
            switch (b.node->kind)
            {
                case IF_STMT:
                {
                    const IfThenElse &ITE =
                        dynamic_cast<IfThenElse &>(*b.node);
                    switch (b.idx)
                    {
                        case IfThenElse::COND:
                            insertBranch(Bs, ITE.lb(), b.node,
                                BRANCH_UNKNOWN);
                            break;
                        case IfThenElse::THEN:
                            insertBranch(Bs, ITE.lb(), b.node,
                                BRANCH_TRUE);
                            break;
                        case IfThenElse::ELSE:
                            insertBranch(Bs, ITE.lb(), b.node,
                                BRANCH_FALSE);
                            break;
                        default:
                            break;
                    }
                    break;
                }
                case SWITCH_STMT:
                {
                    const Switch &Sw = dynamic_cast<Switch &>(*b.node);
                    switch (b.idx)
                    {
                        case Switch::COND:
                            insertBranch(Bs, Sw.lb(), b.node, BRANCH_UNKNOWN);
                            break;
                        default:
                        {
                            uint64_t mask = 0x1;
                            mask <<= (b.idx - 1);
                            if (mask == 0x0)
                                break;          // TODO: handle somehow
                            insertBranch(Bs, Sw.lb(), b.node, mask);
                            break;
                        }
                    }
                    break;
                }
                default:
                    break;
            }
        }

        switch (E.event)
        {
            case CLL:
            {
                auto j = i; ++j;
                if (j == iend) continue;
                Chunk line2 = getLine(*j);
                const auto *r = getFunc(line2);
                if (r == nullptr) continue;
                const Func &g = *r;
                g.analyze();
                Vars *Ws = &g.vars;

                const auto *call = getCall(*g.getBody(), line2.lo, line2.hi);
                // assert(call != nullptr);
                if (call == nullptr) continue;
                auto k = call->begin();
                bool any = false;
                for (const auto &child: f)
                {
                    if (k == call->end())    break;
                    if (child->kind != DECL) continue;
                    const Decl &param = dynamic_cast<Decl &>(*child);
                    bool live = false;
                    for (const auto *v: Vs->get(param))
                        live = live || (Ls.find(v) != Ls.end());
                    if (live)
                    {
                        const auto &arg = *k;
                        setLive(*Ws, arg, arg->lo, arg->hi, Ls);
                    }
                    any = any || live;
                    ++k;
                }
                if (any)
                {
                    const NodePtr &body = *g.getBody();
                    P.push(g, g.lo, body->lo);
                    printBody(P, body);
                    slice(P, *Vs, body, body, line2.lo, line2.hi, Ns, Ts, Fs);
                }
                continue;
            }
            case RET:
            {
                auto j = i;
                if (j == T.begin()) continue;
                --j;
                if (j == iend) continue;
                line = getLine(*j);
                const auto *t = getFunc(line);
                if (t == nullptr) continue;
                const Func &f = *t;
                f.analyze();
                Vars *Vs = &f.vars;

                if (!isLive(*Vs, *f.getBody(), line.lo, line.hi, Ls, false, E.target))
                    continue;

                ++j; ++j;
                if (j == iend) continue;
                Chunk line2 = getLine(*j);
                const auto *r = getFunc(line2);
                if (r == nullptr) continue;
                const Func &g = *r;
                g.analyze();
                Vars *Ws = &g.vars;

                // Find the return statement:
                while (!isReturn(*g.getBody(), line2.lo, line2.hi))
                {
                    ++j;
                    if (j == iend) break;
                    line2 = getLine(*j);
                    const auto *s = getFunc(line2);
                    if (s != r)
                    {
                        j = iend;
                        break;
                    }
                }
                if (j == iend) continue;
                debug("CALL   = %s%s%s", CYAN, line.str().c_str(), OFF);
                debug("RETURN = %s%s%s", CYAN, line2.str().c_str(), OFF);

                const auto *call = getCall(*f.getBody(), line.lo, line.hi);
                if (call != nullptr)
                {
                    auto k = g.begin();
                    for (const auto &arg: *call)
                    {
                        if (k == f.end())      break;
                        if (arg->kind != EXPR) continue;
                        const Expr &expr = dynamic_cast<Expr &>(*arg);
                        bool live = (expr.lvals.size() > 0);
                        if (live)
                        {
                            const auto &param = *k;
                            debug("LIVE: %s\n", param->str().c_str());
                            setLive(*Ws, param, param->lo, param->hi, Ls);
                        }
                        ++k;
                    }
                }
                setLive(*Ws, *g.getBody(), line2.lo, line2.hi, Ls);

                const NodePtr &body = *g.getBody();
                P.push(g, g.lo, body->lo);
                printBody(P, body);
                debug("SLICE: %s", line2.str().c_str());
                slice(P, *Vs, body, body, line2.lo, line2.hi, Ns, Ts, Fs);
                continue;
            }
            default:
                break;
        }

        if (isLive(*Vs, body, line.lo, line.hi, Ls, false, E.target))
        {
            P.push(f, f.lo, body->lo);
            printBody(P, body);
            if (config.comments)
                printItemComments(P, f);
            slice(P, *Vs, body, body, line.lo, line.hi, Ns, Ts, Fs);
            if (E.target)
            {
                switch (config.cmd)
                {
                    case COMMAND_FLIP_BRANCH:
                    {
                        const Node *branch = getBranch(body, line.lo, line.hi);
                        if (branch == nullptr)
                            break;
                        uint64_t mask = getBranchMask(Bs, branch->lb());
                        mask = (mask == 0x0? BRANCH_FALSE: mask);
                        mask |= config.mask;
                        switch (branch->kind)
                        {
                            case IF_STMT:
                            {
                                mask &= BRANCH_BOTH;
                                if (mask == BRANCH_BOTH)
                                    error("both the then-branch and else-branch are already covered");
                                const IfThenElse &ITE = dynamic_cast<const IfThenElse &>(*branch);
                                const NodePtr &cond = ITE.child[IfThenElse::COND];
                                std::string check("assert(");
                                if (mask == BRANCH_TRUE)
                                    check += "!(";
                                check += cond->str();
                                if (mask == BRANCH_TRUE)
                                    check += ')';
                                check += ");    /* BRANCH LOCATION */";
                                P.edit(*branch, check.c_str());
                                break;
                            }
                            case SWITCH_STMT:
                            {
                                const Switch &Sw = dynamic_cast<const Switch &>(*branch);
                                std::string check;
                                getSwitchAssert(Sw, mask, check);
                                P.edit(*branch, check.c_str());
                                break;
                            }
                            default:
                                break;
                        }
                        break;
                    }
                    case COMMAND_TRACE: case COMMAND_GET_BRANCH:
                        As.insert({line.lb(), "TRACE LOCATION"});
                        break;
                }
            }
            if (E.target)
            {
                if (config.label.crash != nullptr)
                    As.insert({line.lb(), config.label.crash});
                for (int i = -config.window; i < config.window; i++)
                {
                    if (i == 0)
                        continue;
                    Chunk ctx = getLine(E, i);
                    if (!f.intersects(ctx))
                        continue;
                    print(P, body, ctx.lo, ctx.hi);
                }
            }
        }

        debug("%sEXE%s %s:%u:\n", GREEN, OFF, E.file, E.line);
        debug("\tline = %s%s%s\n", CYAN, l.c_str(), OFF);
        debug("\tlive = {");
        bool prev = false;
        for (const auto *v: Ls)
        {
            debug("%s%s", (prev? ",": ""), v->x.str().c_str());
            prev = true;
        }
        debug("}\n");

       if (config.cmd != COMMAND_GET_BRANCH &&
               P.getTokenCount() >= config.tokens)
           break;
    }

    if (config.context)
        printContext(P, As, Ns, Ts, Fs, config.comments);

    debug("----------------------------------------\n");
    option_tty = isatty(fileno(out));
    P.print(As);
    fputc('\n', out);

    debug("----------------------------------------\n");
    debug("Names = ");
    for (const auto &n: Ns)
        debug("%s ", n.str().c_str());
    debug("\n");
    debug("Types = ");
    for (const auto &t: Ts)
        debug("%s ", t.str().c_str());
    debug("\n");
    debug("Fields = ");
    for (const auto &f: Fs)
        debug("%s ", f.str().c_str());
    debug("\n");

    if (config.cmd == COMMAND_GET_BRANCH)
    {
        const char *filename = "BRANCH.dump";
        FILE *stream = fopen(filename, "w");
        if (stream == nullptr)
            error("failed to open \"%s\" for writing: %s", filename,
                strerror(errno));
        for (const auto &E: Bs)
        {
            Loc loc = E.first;
            const Taken &T = E.second;
            switch (T.node->kind)
            {
                case IF_STMT:
                {
                    const char *b = "[2]/2";
                    switch (T.mask)
                    {
                        case BRANCH_TRUE:
                            b = "[1]/2";
                            break;
                        case BRANCH_BOTH:
                            b = "[1,2]/2";
                            break;
                        default:
                            break;
                    }
                    fprintf(stream, "%s:%u %s\n", loc.filename(),
                        loc.lineno(), b);
                    break;
                }
                case SWITCH_STMT:
                {
                    fprintf(stream, "%s:%u ", loc.filename(), loc.lineno());
                    const Switch &Sw = dynamic_cast<const Switch &>(*T.node);
                    int idx = 0;
                    uint64_t mask = getCaseMask(Sw.child[Switch::BODY], idx);
                    uint64_t m = 0x1ull;
                    putc('[', stream);
                    bool first = true;
                    for (int i = 1; m != 0; i++, m <<= 1)
                    {
                        if (m & T.mask)
                        {
                            fprintf(stream, "%s%d", (first? "": ","), i);
                            first = false;
                        }
                    }
                    fprintf(stream, "]/%u\n", __builtin_popcount(mask));
                    break;
                }
                default:
                    break;
            }
        }
        fclose(stream);
        printf("%sSaved %zu branches into \"%s\"...%s\n", CYAN, Bs.size(),
            filename, OFF);
    }

    fclose(out);
}

/*
 * Parse integer from string.
 */
static int64_t parseInt(const char *opt, const char *val, int64_t lb,
    int64_t ub)
{
    bool neg = (val[0] == '-');
    val += (neg? 1: 0);
    char *end = NULL;
    errno = 0;
    int64_t r = strtoull(val, &end, 0);
    r = (neg? -r: r);
    if (errno != 0 || end == NULL || *end != '\0' || r < lb || r > ub)
        error("failed to parse `%s' option; expected integer within the "
            "range %zd..%zd; found \"%s\"", opt, lb, ub, val);
    return r;
}

/*
 * Parse a Boolean from a string.
 */
static bool parseBool(const char *opt, const char *val)
{
    if (val == nullptr)
        return true;
    if (strcmp(val, "true") == 0 || strcmp(val, "1") == 0)
        return true;
    if (strcmp(val, "false") == 0 || strcmp(val, "0") == 0)
        return false;
    error("failed to parse `%s' option; expected true or false; "
        "found \"%s\"", opt, val);
}

/*
 * Parse coverage.
 */
static uint64_t parseCoverage(const char *opt, const char *val)
{
    if (*val != '[')
        error("failed to parse `%s' option; expected `['", opt);
    val++;
    uint64_t mask = 0x0;
    while (*val != ']')
    {
        char *end = NULL;
        errno = 0;
        int64_t r = strtoull(val, &end, 0);
        if (errno != 0 || end == nullptr || r <= 0 || r > 64)
            error("failed to parse `%s' option; expected integer within the "
                "range 1..64", opt);
        mask |= (0x1ull << (r-1));
        val = end;
        if (*val == ']')
            break;
        if (*val == ',')
            val++;
        else
            error("failed to parse `%s' option; expected `,' or `]'", opt);
    }
    val++;
    if (*val != '\0')
        error("failed to parse `%s' option; trailing characters");
    return mask;
}

/*
 * Options.
 */
enum Option
{
    OPTION_COMMENTS,
    OPTION_CONTEXT,
    OPTION_COVERAGE,
    OPTION_DEBUG,
    OPTION_END,
    OPTION_LABEL_CRASH,
    OPTION_LABEL_FIX,
    OPTION_LOCATION,
    OPTION_OUTPUT,
    OPTION_TARGET,
    OPTION_TOKENS,
    OPTION_TTY,
    OPTION_WINDOW,
    OPTION_HELP,
};

/*
 * Usage message.
 */
static void usage(FILE *stream, const char *progname)
{
    fprintf(stream,
        "%susage%s: %s [OPTIONS] COMMAND SRC-PATH/ TRACE\n"
        "\n"
        "COMMAND:\n"
        "\ttrace\n"
        "\t\tPrint trace.\n"
        "\tflip-branch\n"
        "\t\tReplace a branch with a negated assertion.\n"
        "\tget-branch\n"
        "\t\tPrint branch information to a file.\n"
        "\n"
        "OPTIONS:\n"
        "\t--comments[=false]\n"
        "\t\tPrint relevant comments.\n"
        "\t\tDefault: false.\n"
        "\t--context[=false]\n"
        "\t\tPrint relevant context (types/defines/globals/etc.).\n"
        "\t\tDefault: true\n"
        "\t--coverage[=COVERGAE]\n"
        "\t\tUse COVERAGE for flip-branch.\n"
        "\t--debug[=false]\n"
        "\t\tPrint debug information.\n"
        "\t\tDefault: false\n"
        "\t--end LOCATION\n"
        "\t\tStop processing the TRACE at LOCATION.\n"
        "\t\tDefault: (none)\n"
        "\t--label-crash LABEL\n"
        "\t\tAnnotate the crash location with LABEL.\n"
        "\t\tDefault: \"CRASH LOCATION\"\n"
        "\t--label-fix LABEL\n"
        "\t\tAnnotate the fix location(s) with LABEL.\n"
        "\t\tDefault: (none)\n"
        "\t--output FILE, -o FILE\n"
        "\t\tWrite result to FILE.\n"
        "\t\tDefault: FILE=stdout\n"
        "\t--target LOCATION\n"
        "\t\tSet LOCATION as the target\n"
        "\t\tDefault: (last location in TRACE)\n"
        "\t--tokens NUM, -T NUM\n"
        "\t\tLimit output to NUM tokens.\n"
        "\t\tDefault: 1000\n"
        "\t--window WINDOW, -w WINDOW\n"
        "\t\tPrint an additional WINDOW lines of context around the crash "
            "location.\n"
        "\t\tDefault: WINDOW=0\n"
        "\t--tty[=false]\n"
        "\t\tForce terminal mode (prints colors)\n"
        "\t\tDefault: off\n"
        "\t--help, -h\n"
        "\t\tPrint this help message.\n"
        "\n",
        YELLOW, OFF, progname);
}

/*
 * Main.
 */
int main(int argc, char **argv)
{
    option_tty = isatty(STDERR_FILENO);
    int option_window = 0;
    size_t option_tokens = 1000;
    std::string option_output("-");
    std::string option_label_crash("CRASH LOCATION");
    std::string option_label_fix("");
    std::string option_end("-"), option_target("-");
    bool option_comments = false, option_context = true;
    uint64_t option_coverage = 0x0;

    const int req_arg = required_argument, opt_arg = optional_argument,
        no_arg = no_argument;
    static const struct option long_options[] =
    {
        {"comments",    opt_arg, nullptr, OPTION_COMMENTS},
        {"context",     opt_arg, nullptr, OPTION_CONTEXT},
        {"coverage",    req_arg, nullptr, OPTION_COVERAGE},
        {"debug",       opt_arg, nullptr, OPTION_DEBUG},
        {"end",         req_arg, nullptr, OPTION_END},
        {"label-crash", req_arg, nullptr, OPTION_LABEL_CRASH},
        {"label-fix",   req_arg, nullptr, OPTION_LABEL_FIX},
        {"output",      req_arg, nullptr, OPTION_OUTPUT},
        {"target",      req_arg, nullptr, OPTION_TARGET},
        {"tokens",      req_arg, nullptr, OPTION_TOKENS},
        {"tty",         opt_arg, nullptr, OPTION_TTY},
        {"window",      req_arg, nullptr, OPTION_WINDOW},
        {"help",        no_arg,  nullptr, OPTION_HELP},
        {nullptr,       no_arg,  nullptr, 0}
    };

    while (true)
    {
        int idx;
        int opt = getopt_long(argc, argv, "o:w:T:h", long_options, &idx);
        if (opt < 0)
            break;
        switch (opt)
        {
            case OPTION_COMMENTS:
                option_comments = parseBool("--comments", optarg);
                break;
            case OPTION_CONTEXT:
                option_context = parseBool("--context", optarg);
                break;
            case OPTION_COVERAGE:
                option_coverage = parseCoverage("--coverage", optarg);
                break;
            case OPTION_DEBUG:
                option_debug = parseBool("--debug", optarg);
                break;
            case OPTION_END:
                if (!parseLoc(optarg))
                    error("invalid location \"%s\" for `--end'", optarg);
                option_end = optarg;
                break;
            case OPTION_LABEL_CRASH:
                option_label_crash = optarg;
                break;
            case OPTION_LABEL_FIX:
                option_label_fix = optarg;
                break;
            case OPTION_OUTPUT: case 'o':
                option_output = optarg;
                break;
            case OPTION_TARGET:
                if (!parseLoc(optarg))
                    error("invalid location \"%s\" for `--target'", optarg);
                option_target = optarg;
                break;
            case OPTION_TOKENS: case 'T':
                option_tokens = parseInt("--tokens", optarg, 0, 64000000000);
                break;
            case OPTION_TTY:
                option_tty = parseBool("--tty", optarg);
                break;
            case OPTION_WINDOW: case 'w':
                option_window = parseInt("--window", optarg, 0, 1000);
                break;
            case OPTION_HELP:
                usage(stdout, argv[0]);
                exit(EXIT_SUCCESS);
            default:
                usage(stderr, argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    if (argv[optind+0] == nullptr)
        error("missing command; try `%s --help' for more information",
            argv[0]);
    if (argv[optind+1] == nullptr)
        error("missing source path; try `%s --help' for more information",
            argv[0]);
    if (argv[optind+2] == nullptr)
        error("missing trace file; try `%s --help' for more information",
            argv[0]);
    if (argv[optind+3] != nullptr)
        error("extraneous argument \"%s\"; try `%s --help' for more "
            "information", argv[optind+2], argv[0]);

    const char *path = argv[optind+1], *trace = argv[optind+2];
    buildIndex(path);
    TRACE T;
    parseTrace(trace, option_target.c_str(), option_end.c_str(), T);

    Config config;
    const char *cmd = argv[optind+0];
    if (strcmp(cmd, "trace") == 0)
        config.cmd = COMMAND_TRACE;
    else if (strcmp(cmd, "flip-branch") == 0)
        config.cmd = COMMAND_FLIP_BRANCH;
    else if (strcmp(cmd, "get-branch") == 0)
        config.cmd = COMMAND_GET_BRANCH;
    else
        error("invalid command \"%s\"; try `%s --help' for more information",
            cmd, argv[0]);
    config.context     = option_context;
    config.comments    = option_comments;
    config.window      = option_window;
    config.tokens      = option_tokens;
    config.mask        = option_coverage;
    config.label.crash =
        (option_label_crash == ""? nullptr: option_label_crash.c_str());
    config.label.fix   =
        (option_label_fix == ""? nullptr: option_label_fix.c_str());
    config.output      = option_output.c_str();

    summarizeTrace(config, T);

    return 0;
}

