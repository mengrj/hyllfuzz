
/* BEGIN STUBs */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define Bool int
typedef struct _XExtData XExtData;
struct _XPrivate;
typedef unsigned int CARD32;
#define XID CARD32
#define KeySym CARD32
#define Font CARD32
typedef char *XPointer;
struct _XrmHashBucketRec;
typedef struct ScreenFormat ScreenFormat;
typedef struct Screen Screen;
typedef struct xEvent xEvent;
typedef struct XEvent XEvent;
typedef struct xError xError;
typedef struct XErrorEvent XErrorEvent;
typedef struct XGenericEventCookie XGenericEventCookie;
typedef struct XModifierKeymap XModifierKeymap;
typedef struct xXIAnyInfo xXIAnyInfo;

#define xFalse	0

struct _XPrivate;
#define Status int

typedef struct
{
    int         type;
    int         sourceid;
} XIAnyClassInfo;

typedef struct
{
    int                 deviceid;
    char                *name;
    int                 use;
    int                 attachment;
    Bool                enabled;
    int                 num_classes;
    XIAnyClassInfo      **classes;
} XIDeviceInfo;

typedef struct
{
    uint8_t data[/*sz_xReply=*/32];
} xReply;

/**
 * Query the server for information about a specific device or all input
 * devices.
 */
typedef struct {
    uint8_t     reqType;                /**< Input extension major code */
    uint8_t     ReqType;                /**< Always ::X_XIQueryDevice */
    uint16_t    length;                 /**< Length in 4 byte units */
    uint16_t    deviceid;
    uint16_t    pad;
} xXIQueryDeviceReq;
#define sz_xXIQueryDeviceReq                    8

typedef struct {
    uint8_t     repType;                /**< ::X_Reply */
    uint8_t     RepType;                /**< Always ::X_XIQueryDevice */
    uint16_t    sequenceNumber;
    uint32_t    length;
    uint16_t    num_devices;
    uint16_t    pad0;
    uint32_t    pad1;
    uint32_t    pad2;
    uint32_t    pad3;
    uint32_t    pad4;
    uint32_t    pad5;
} xXIQueryDeviceReply;
#define sz_xXIQueryDeviceReply                  32

typedef struct _XDisplay Display;
struct _XDisplay
{
    XExtData *ext_data; /* hook for extension to hang data */
    struct _XFreeFuncs *free_funcs; /* internal free functions */
    int fd;         /* Network socket. */
    int conn_checker;         /* ugly thing used by _XEventsQueued */
    int proto_major_version;/* maj. version of server's X protocol */
    int proto_minor_version;/* minor version of server's X protocol */
    char *vendor;       /* vendor of the server hardware */
        XID resource_base;  /* resource ID base */
    XID resource_mask;  /* resource ID mask bits */
    XID resource_id;    /* allocator current ID */
    int resource_shift; /* allocator shift to correct bits */
    XID (*resource_alloc)(  /* allocator function */
        struct _XDisplay*
        );
    int byte_order;     /* screen byte order, LSBFirst, MSBFirst */
    int bitmap_unit;    /* padding and data requirements */
    int bitmap_pad;     /* padding requirements on bitmaps */
    int bitmap_bit_order;   /* LeastSignificant or MostSignificant */
    int nformats;       /* number of pixmap formats in list */
    ScreenFormat *pixmap_format;    /* pixmap format list */
    int vnumber;        /* Xlib's X protocol version number. */
    int release;        /* release of the server */
    struct _XSQEvent *head, *tail;  /* Input event queue. */
    int qlen;       /* Length of input event queue */
    unsigned long last_request_read; /* seq number of last event read */
    unsigned long request;  /* sequence number of last request. */
    char *last_req;     /* beginning of last request, or dummy */
    char *buffer;       /* Output buffer starting address. */
    char *bufptr;       /* Output buffer index pointer. */
    char *bufmax;       /* Output buffer maximum+1 address. */
    unsigned max_request_size; /* maximum number 32 bit words in request*/
    struct _XrmHashBucketRec *db;
    int (*synchandler)( /* Synchronization handler */
        struct _XDisplay*
        );
    char *display_name; /* "host:display" string used on this connect*/
    int default_screen; /* default screen for operations */
    int nscreens;       /* number of screens on this server*/
    Screen *screens;    /* pointer to list of screens */
    unsigned long motion_buffer;    /* size of motion buffer */
    volatile unsigned long flags;      /* internal connection flags */
    int min_keycode;    /* minimum defined keycode */
    int max_keycode;    /* maximum defined keycode */
    KeySym *keysyms;    /* This server's keysyms */
    XModifierKeymap *modifiermap;   /* This server's modifier keymap */
    int keysyms_per_keycode;/* number of rows */
    char *xdefaults;    /* contents of defaults from server */
    char *scratch_buffer;   /* place to hang scratch buffer */
    unsigned long scratch_length;   /* length of scratch buffer */
    int ext_number;     /* extension number on this display */
    struct _XExten *ext_procs; /* extensions initialized on this display */
    /*
     * the following can be fixed size, as the protocol defines how
     * much address space is available.
     * While this could be done using the extension vector, there
     * may be MANY events processed, so a search through the extension
     * list to find the right procedure for each event might be
     * expensive if many extensions are being used.
     */
    Bool (*event_vec[128])( /* vector for wire to event */
        Display *   /* dpy */,
        XEvent *    /* re */,
        xEvent *    /* event */
        );
    Status (*wire_vec[128])( /* vector for event to wire */
        Display *   /* dpy */,
        XEvent *    /* re */,
        xEvent *    /* event */
        );
    KeySym lock_meaning;       /* for XLookupString */
    struct _XLockInfo *lock;   /* multi-thread state, display lock */
    struct _XInternalAsync *async_handlers; /* for internal async */
    unsigned long bigreq_size; /* max size of big requests */
    struct _XLockPtrs *lock_fns; /* pointers to threads functions */
    void (*idlist_alloc)(      /* XID list allocator function */
        Display *   /* dpy */,
        XID *       /* ids */,
        int     /* count */
        );
    /* things above this line should not move, for binary compatibility */
    struct _XKeytrans *key_bindings; /* for XLookupString */
    Font cursor_font;      /* for XCreateFontCursor */
    struct _XDisplayAtoms *atoms; /* for XInternAtom */
    unsigned int mode_switch;  /* keyboard group modifiers */
    unsigned int num_lock;  /* keyboard numlock modifiers */
    struct _XContextDB *context_db; /* context database */
    Bool (**error_vec)( /* vector for wire to error */
        Display     *   /* display */,
        XErrorEvent *   /* he */,
        xError      *   /* we */
        );
    /*
     * Xcms information
     */
    struct {
       XPointer defaultCCCs;  /* pointer to an array of default XcmsCCC */
       XPointer clientCmaps;  /* pointer to linked list of XcmsCmapRec */
       XPointer perVisualIntensityMaps;
                  /* linked list of XcmsIntensityMap */
    } cms;
    struct _XIMFilter *im_filters;
    struct _XSQEvent *qfree; /* unallocated event queue elements */
    unsigned long next_event_serial_num; /* inserted into next queue elt */
    struct _XExten *flushes; /* Flush hooks */
    struct _XConnectionInfo *im_fd_info; /* _XRegisterInternalConnection */
    int im_fd_length;   /* number of im_fd_info */
    struct _XConnWatchInfo *conn_watchers; /* XAddConnectionWatch */
    int watcher_count;  /* number of conn_watchers */
    XPointer filedes;   /* struct pollfd cache for _XWaitForReadable */
    int (*savedsynchandler)( /* user synchandler when Xlib usurps */
        Display *   /* dpy */
        );
    XID resource_max;   /* allocator max ID */
    int xcmisc_opcode;  /* major opcode for XC-MISC */
    struct _XkbInfoRec *xkb_info; /* XKB info */
    struct _XtransConnInfo *trans_conn; /* transport connection object */
    struct _X11XCBPrivate *xcb; /* XCB glue private data */

    /* Generic event cookie handling */
    unsigned int next_cookie; /* next event cookie */
    /* vector for wire to generic event, index is (extension - 128) */
    Bool (*generic_event_vec[128])(
        Display *   /* dpy */,
        XGenericEventCookie *   /* Xlib event */,
        xEvent *    /* wire event */);
    /* vector for event copy, index is (extension - 128) */
    Bool (*generic_event_copy_vec[128])(
        Display *   /* dpy */,
        XGenericEventCookie *   /* in */,
        XGenericEventCookie *   /* out*/);
    void *cookiejar;  /* cookie events returned but not claimed */
};

typedef struct {        /* public to extension, cannot be changed */
    int extension;      /* extension number */
    int major_opcode;   /* major op-code assigned by server */
    int first_event;    /* first event number for the extension */
    int first_error;    /* first error number for the extension */
} XExtCodes;

typedef struct _XExtDisplayInfo {
    struct _XExtDisplayInfo *next;  /* keep a linked list */
    Display *display;           /* which display this is */
    XExtCodes *codes;           /* the extension protocol codes */
    XPointer data;          /* extra data for extension to use */
} XExtDisplayInfo;

#define LockDisplay(dpy)        /* NOP */
#define UnlockDisplay(dpy)      /* NOP */
#define Xmalloc(sz)             malloc(sz)
#define Xfree(sz)               free(sz)
#define Xcalloc(nmemb, sz)      calloc((nmemb), (sz))
#define SyncHandle()            /* NOP */
#define GetReq(ty,req)                          \
    do {                                        \
        req = (x ## ty ## Req *)(dpy->bufptr);  \
        memset(req, 0x0, sizeof(*req));         \
    } while (0)
static Status _XReply(Display *dpy, xReply *rep, int extra, Bool discard)
{
    return (fread(rep, sizeof(xReply), 1, stdin) == 1);
}
static int _XRead(Display *dpy, char *data, long size)
{
	return (fread(data, size, 1, stdin) == 1);
}
static Display *XOpenDisplay(const char *name)
{
    Display *dpy = (Display *)malloc(sizeof(Display));
    dpy->bufptr = (char *)malloc(BUFSIZ);
    return dpy;
}

#define XInput_2_0	7
static XExtDisplayInfo *XInput_find_display(Display *dpy)
{
    XExtDisplayInfo *info = calloc(1, sizeof(XExtDisplayInfo));
    info->codes = calloc(1, sizeof(XExtCodes));
    return info;
}
static int _XiCheckExtInit(Display *dpy, int version, XExtDisplayInfo *info)
{
	return (version == XInput_2_0? 1: -1);
}

#define X_XIQueryDevice                 48

#define XIMasterPointer                         1
#define XIMasterKeyboard                        2
#define XISlavePointer                          3
#define XISlaveKeyboard                         4
#define XIFloatingSlave                         5

#define XIAllDevices                            0

typedef struct {
    uint16_t    deviceid;
    uint16_t    use;            /**< ::XIMasterPointer, ::XIMasterKeyboard,
                                     ::XISlavePointer, ::XISlaveKeyboard,
                                     ::XIFloatingSlave */
    uint16_t    attachment;     /**< Current attachment or pairing.*/
    uint16_t    num_classes;    /**< Number of classes following this struct. */
    uint16_t    name_len;       /**< Length of name in bytes. */
    uint8_t     enabled;        /**< TRUE if device is enabled. */
    uint8_t     pad;
} xXIDeviceInfo;

/* END STUBs */

XIDeviceInfo*
XIQueryDevice(Display *dpy, int deviceid, int *ndevices_return)
{
    XIDeviceInfo        *info = NULL;
    xXIQueryDeviceReq   *req;
    xXIQueryDeviceReply reply;
    char                *ptr;
    char                *end;
    int                 i;
    char                *buf = NULL;

    XExtDisplayInfo *extinfo = XInput_find_display(dpy);

    LockDisplay(dpy);
    if (_XiCheckExtInit(dpy, XInput_2_0, extinfo) == -1)
        goto error_unlocked;

    GetReq(XIQueryDevice, req);
    req->reqType  = extinfo->codes->major_opcode;
    req->ReqType  = X_XIQueryDevice;
    req->deviceid = deviceid;

    if (!_XReply(dpy, (xReply*) &reply, 0, xFalse))
        goto error;

    if (reply.length < INT_MAX / 4)
    {
        *ndevices_return = reply.num_devices;
        info = Xmalloc((reply.num_devices + 1) * sizeof(XIDeviceInfo));
        buf = Xmalloc(reply.length * 4);
    }
    else
    {
        *ndevices_return = 0;
        info = NULL;
        buf = NULL;
    }

    if (!info || !buf)
        goto error;

    _XRead(dpy, buf, reply.length * 4);
    ptr = buf;
    end = buf + reply.length * 4;

    /* info is a null-terminated array */
    info[reply.num_devices].name = NULL;

    for (i = 0; i < reply.num_devices; i++)
    {
        int             nclasses;
        size_t          sz;
        XIDeviceInfo    *lib = &info[i];
        xXIDeviceInfo   *wire = (xXIDeviceInfo*)ptr;

        if (ptr + sizeof(xXIDeviceInfo) > end)
            goto error_loop;

        lib->deviceid    = wire->deviceid;
        lib->use         = wire->use;
        lib->attachment  = wire->attachment;
        lib->enabled     = wire->enabled;
        nclasses         = wire->num_classes;

        ptr += sizeof(xXIDeviceInfo);

        if (ptr + wire->name_len > end)
            goto error_loop;

        lib->name = Xcalloc(wire->name_len + 1, 1);
        if (lib->name == NULL)
            goto error_loop;
        strncpy(lib->name, ptr, wire->name_len);
        lib->name[wire->name_len] = '\0';
        ptr += ((wire->name_len + 3)/4) * 4;

#if 0
        sz = size_classes((xXIAnyInfo*)ptr, nclasses);
        lib->classes = Xmalloc(sz);
        if (lib->classes == NULL)
        {
            Xfree(lib->name);
            goto error_loop;
        }
        ptr += copy_classes(lib, (xXIAnyInfo*)ptr, &nclasses);
#else
		lib->classes = NULL;
#endif

        /* We skip over unused classes */
        lib->num_classes = nclasses;
    }

    Xfree(buf);
    UnlockDisplay(dpy);
    SyncHandle();
    return info;

error_loop:
    while (--i >= 0)
    {
        Xfree(info[i].name);
        Xfree(info[i].classes);
    }
error:
    Xfree(info);
    Xfree(buf);
    UnlockDisplay(dpy);
error_unlocked:
    SyncHandle();
    *ndevices_return = -1;
    return NULL;
}

void
XIFreeDeviceInfo(XIDeviceInfo* info)
{
    XIDeviceInfo *ptr = info;
    while(ptr->name)
    {
        Xfree(ptr->classes);
        Xfree(ptr->name);
        ptr++;
    }
    Xfree(info);
}

enum print_format {
    FORMAT_NONE,
    FORMAT_SHORT,
    FORMAT_LONG,
    FORMAT_NAME,
    FORMAT_ID,
};

static void
print_info_xi2(Display* display, XIDeviceInfo *dev, enum print_format format)
{
    if (format == FORMAT_NAME)
    {
        printf("%s\n", dev->name);
        return;
    } else if (format == FORMAT_ID)
    {
        printf("%d\n", dev->deviceid);
        return;
    }

    printf("%-40s\tid=%d\t[", dev->name, dev->deviceid);
    switch(dev->use)
    {
        case XIMasterPointer:
            printf("master pointer  (%d)]\n", dev->attachment);
            break;
        case XIMasterKeyboard:
            printf("master keyboard (%d)]\n", dev->attachment);
            break;
        case XISlavePointer:
            printf("slave  pointer  (%d)]\n", dev->attachment);
            break;
        case XISlaveKeyboard:
            printf("slave  keyboard (%d)]\n", dev->attachment);
            break;
        case XIFloatingSlave:
            printf("floating slave]\n");
            break;
    }

    if (format == FORMAT_SHORT)
        return;

    if (!dev->enabled)
        printf("\tThis device is disabled\n");

    /* print_classes_xi2(display, dev->classes, dev->num_classes); */
}

static int
list_xi2(Display *display,
         enum print_format format)
{
    int ndevices;
    int i, j;
    XIDeviceInfo *info, *dev;

    info = XIQueryDevice(display, XIAllDevices, &ndevices);

    for(i = 0; i < ndevices; i++)
    {
        dev = &info[i];
        if (dev->use == XIMasterPointer || dev->use == XIMasterKeyboard)
        {
            if (format == FORMAT_SHORT || format == FORMAT_LONG)
            {
                if (dev->use == XIMasterPointer)
                    printf("⎡ ");
                else
                    printf("⎣ ");
            }

            print_info_xi2(display, dev, format);
            for (j = 0; j < ndevices; j++)
            {
                XIDeviceInfo* sd = &info[j];

                if ((sd->use == XISlavePointer || sd->use == XISlaveKeyboard) &&
                     (sd->attachment == dev->deviceid))
                {
                    if (format == FORMAT_SHORT || format == FORMAT_LONG)
                        printf("%s   ↳ ", dev->use == XIMasterPointer ? "⎜" : " ");
                    print_info_xi2(display, sd, format);
                }
            }
        }
    }

    for (i = 0; i < ndevices; i++)
    {
        dev = &info[i];
        if (dev->use == XIFloatingSlave)
        {
            printf("∼ ");
            print_info_xi2(display, dev, format);
        }
    }


    XIFreeDeviceInfo(info);
    return EXIT_SUCCESS;
}

int main(void)
{
    Display *dpy = XOpenDisplay(":0");
    return list_xi2(dpy, FORMAT_SHORT);
}

