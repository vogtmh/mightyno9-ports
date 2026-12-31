/* Numeric MN9CameraLimits bounds recovered from the locally owned Tutorial.
   Flags: left/right/bottom/top. See tools/export_camera_zones.js. */
#ifndef MN9_TUTORIAL_CAMERA_ZONES_H
#define MN9_TUTORIAL_CAMERA_ZONES_H
/* view (CAMERA_ZONE_FRAMING stages): CameraExtraOffset X and Z, CameraExtraRotation pitch in radians, the volume's
   near face X. limit: GetLimitBox() y0 z0 y1 z1 (a linked CameraLimits actor's bounds, else box).
   too_tall: CameraTooTallPriority (0 NoneZ = follow, 1 centre, 2 bottom, 3 top pin the height); force_zoom: 0 none,
   1 vertical, 2 horizontal (the view fits the limit box); zoom_speed / rotation_speed: FInterpTo rates of the
   distance and the pitch. */
typedef struct {
    float box[4]; int flags, priority; float speed; float view[4]; float limit[4]; int too_tall, force_zoom;
    float zoom_speed, rotation_speed;
} CameraZone;
#define CAMERA_ZONE_FRAMING 16
/* bFallbackToLowerPriority (class default true; exported for Water Works only so far): borrow missing limits from a
   touching zone one priority lower, and measure limits with the camera's current pitch / distance. */
#define CAMERA_ZONE_FALLBACK 32
#define CAMERA_ZONE_HIGHWAY_TUNNEL 64
#define CAMERA_ZONE_HIGHWAY_SUNSET 128
#define CAMERA_ZONE_HIGHWAY_SCROLL 256
#define CAMERA_ZONE_CENTER_Y 512
/* A zone Kismet destroys (SeqAct_Destroy): ignored once limit_events carries this bit. */
#define CAMERA_ZONE_REMOVABLE 1024
#define CAMERA_ZONE_HIGHWAY_EVENTS (CAMERA_ZONE_HIGHWAY_TUNNEL | CAMERA_ZONE_HIGHWAY_SUNSET)
/* MN9CameraLimits_2 in Map10_Tutorial_Persistent00: lower street at the first 1-Up. */
#define TUTORIAL_LOWER_STREET_ZONE 11
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
static const CameraZone tutorial_camera_zones[] = {
    {{2944.256f,-98,5295.744f,1202},13,1,4},
    {{63120.063f,290,64879.938f,1314},15,0,4},
    {{56048,64,57728,704},3,0,4},
    {{56048,-664,57728,336},6,0,4},
    {{20168,-96.168f,20968,1472.168f},4,1,2},
    {{32096,-40,33760,88},3,0,4},
    {{43807.195f,222,52764.805f,1122},14,0,4},
    {{17988,72,20188,1472},12,0,2},
    {{40096,190,41896,1090},7,5,4},
    {{10326,198,15626,1498},6,0,4},
    {{56048,672,57728,1184},9,0,4},
    {{32096,-1056,33760,-32},5,0,4},
    {{27127,-96,27977,1464},4,0,4},
    {{57668,237,58180,1187},12,0,4},
    {{62890.211f,290,63013.789f,1190},14,0,4},
    {{51432.223f,-667.976f,52623.777f,319.976f},5,4,4},
    {{9560.582f,-96,10669.418f,1464},6,2,4},
    {{29164,84,34364,1484},14,0,4},
    {{20940,-96,21790,1464},4,0,4},
    {{21764,-162,27164,1138},4,0,4},
    {{37304,190,40304,1090},5,0,4},
    {{27939,-28.699f,29189,1468.699f},4,0,4},
    {{16996,198,18020,1498},4,0,4},
    {{41689,-1760,44039,1240},4,0,4},
    {{41689,-1724,44039,1276},4,0,4},
    {{38034,-2086,40082,-38},6,0,4},
    {{34364,-1056,38064,-32},4,0,4},
    {{37494,-58,39494,242},3,0,4},
    {{52629,-670,56619,30},12,0,4},
    {{15462,192,17162,1512},7,0,4},
    {{2184,-262,10184,1238},5,0,4},
    {{58038,290,62938,1190},14,0,4},
    {{47232,672,47744,928},12,3,4},
    {{33744,-1056,34384,-32},4,0,4}
};
#pragma GCC diagnostic pop
#endif