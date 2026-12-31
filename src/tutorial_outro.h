#ifndef MN9_TUTORIAL_OUTRO_H
#define MN9_TUTORIAL_OUTRO_H

typedef struct {
    float time, position[3], rotation[3];
} BossOutroKey;

static const BossOutroKey boss_outro_keys[] = {
    {0.0f, {0,0,0}, {0,0,0}},
    {0.6f, {0,0,0}, {0,0,0}},
    {1.00178075f, {-416.00293f,0,0}, {0,0,0}},
    {2.09f, {-416.00293f,0,0}, {0,0,0}},
    {2.1029563f, {292.39062f,-288.75586f,-4.94513f}, {0,5.2734375f,97.55859375f}},
    {3.01658058f, {339.63867f,-276.38724f,-3.36734f}, {0,5.537109375f,116.1254883f}},
    {3.24125028f, {352.28613f,-273.07748f,-2.94513f}, {0,5.625f,121.11328125f}},
    {3.38585782f, {-125.88672f,-222.83757f,-40.99369f}, {0,12.83203125f,58.53515625f}},
    {3.89147472f, {-362.25391f,-231.1088f,-34.80876f}, {0,13.0078125f,53.26171875f}},
    {4.94640779f, {-420.23795f,-231.1088f,-34.80876f}, {0,13.0078125f,53.26171875f}}
};

static inline float boss_outro_camera(float time, Camera *camera) {
    static const float position_tangent[10][3] = {
        [4] = {490.630737f,0,0}, [6] = {0,1.6642183f,0},
        [7] = {-1094.734375f,0,0}, [8] = {-134.029861f,0,0}
    };
    static const float rotation_tangent[10][3] = {
        [4] = {0,3.3519478f,200.644455f}, [7] = {0,1.1346312f,-32.35038f}
    };
    int index = 0;
    while (index < 8 && time >= boss_outro_keys[index + 1].time) index++;
    const BossOutroKey *first = &boss_outro_keys[index], *last = &boss_outro_keys[index + 1];
    const float duration = last->time - first->time;
    float fraction = fminf(1.0f, fmaxf(0.0f, (time - first->time) / duration));
    const float blend = index == 4 ? fraction : fraction * fraction * (3.0f - 2.0f * fraction);
    const float leave = index == 4 ? 0 : duration * fraction * (fraction - 1) * (fraction - 1);
    const float arrive = index == 4 ? 0 : duration * fraction * fraction * (fraction - 1);
    float position[3], rotation[3];
    for (int axis = 0; axis < 3; axis++) {
        position[axis] = first->position[axis] + blend * (last->position[axis] - first->position[axis]) +
                         leave * position_tangent[index][axis] + arrive * position_tangent[index + 1][axis];
        rotation[axis] = first->rotation[axis] + blend * (last->rotation[axis] - first->rotation[axis]) +
                         leave * rotation_tangent[index][axis] + arrive * rotation_tangent[index + 1][axis];
    }
    camera->pos[0] = position[1];
    camera->pos[1] = -14700.0f - position[0];
    camera->pos[2] = 30.0f + position[2];
    camera->yaw = (-90.0f + rotation[2]) * 0.017453293f;
    camera->pitch = rotation[1] * 0.017453293f;
    camera->roll = rotation[0] * 0.017453293f;
    static const float times[] = {0,1.6598505f,1.7169576f,1.9389026f,3.162345f,3.219452f,3.379053f,5};
    static const float values[] = {90,90,85,90,90,85,90,90};
    index = 0;
    while (index < 6 && time >= times[index + 1]) index++;
    fraction = fminf(1.0f, fmaxf(0.0f, (time - times[index]) / (times[index + 1] - times[index])));
    if (index != 1 && index != 4) fraction *= fraction * (3.0f - 2.0f * fraction);
    const float fov = values[index] + fraction * (values[index + 1] - values[index]);
    return 1.0f / tanf(fov * 0.0087266463f);
}

static inline float boss_ray_outro_camera(float time, Camera *camera) {
    static const struct {
        float time, position[3], rotation[3], position_tangent[3], rotation_tangent[3];
        int mode;
    } keys[] = {
        {0,{-0.00415039f,0.001953125f,0},{0,0,0},{0,0,0},{0,0,0},2},
        {1.2f,{35.892822f,71.509766f,1.379364f},{-0.6427002f,-0.17028809f,-11.365356f},{90.808388f,181.50391f,0},{-1.585292f,0,-28.971857f},2},
        {1.2666667f,{133.19312f,268.73926f,-6.5152283f},{-2.1807861f,0.71960449f,-43.423462f},{2303.071f,2466.0015f,0},{-21.235001f,5.346384f,-555.78259f},2},
        {1.3166667f,{304.58447f,361.88867f,-2.572876f},{-3.1201172f,0.86242676f,-76.206665f},{2643.4663f,0,0},{0,3.8203771f,-482.51956f},2},
        {1.4f,{485.65527f,342.07129f,-9.4033508f},{-3.0377197f,1.2634277f,-107.7594f},{1831.7957f,-1103.5869f,-23.643417f},{8.8090401f,1.5880243f,-410.33948f},2},
        {1.5f,{640.41357f,159.56445f,-6.9075012f},{-1.505127f,1.1535645f,-151.43555f},{0,0,0},{0,-0.87127137f,0},0},
        {1.5333333f,{640.41357f,159.56445f,-15.815216f},{-1.5270996f,1.1315918f,-151.43555f},{0,0,0},{0,0,0},2},
        {1.5833334f,{640.41357f,159.56445f,-6.4280357f},{-1.505127f,1.1535645f,-151.43555f},{0,0,0},{0,0,0},2},
        {1.6333333f,{640.41357f,159.56445f,-11.887425f},{-1.5270996f,1.1315918f,-151.43555f},{0,0,0},{0,0,0},2},
        {1.7f,{640.41357f,159.56445f,-9.5057373f},{-1.5270996f,1.1315918f,-151.43555f},{0,0,27.163214f},{0,0,0},2},
        {1.8166667f,{640.41357f,159.56445f,-6.9075012f},{-1.505127f,1.1535645f,-151.43555f},{0,0,0},{0,0,0},2},
        {2.6500001f,{640.4126f,159.56445f,-6.9075623f},{-1.5490723f,1.1096191f,-151.43555f},{0,0,0},{0,0,0},0},
        {2.6552005f,{1184.2402f,799.55859f,-121.3541f},{-2.1533203f,0.5657959f,-136.75781f},{0,-143.90163f,-92.421616f},{0,0,0},1},
        {5.283f,{982.13086f,609.79395f,-112.53577f},{-2.1533203f,0.54931641f,-136.75781f},{0,-143.90163f,-92.421616f},{0,0,0},0},
        {5.2944503f,{519.79102f,687.75f,34.366943f},{-3.1256104f,-2.7355957f,-99.404297f},{527.26648f,-1212.218f,-218.26192f},{0,0,0},2},
        {5.717f,{626.49756f,354.54688f,-24.221588f},{-2.6202393f,5.8721924f,-127.01843f},{41.219963f,-179.73898f,-31.022141f},{0.47775075f,8.0573969f,-25.11005f},2},
        {6.0999999f,{633.53955f,322.76953f,-29.693741f},{-2.5268555f,7.4432373f,-131.87988f},{31.142517f,0,0},{0.066641033f,1.8689464f,0},1},
        {6.1181483f,{664.07471f,341.42773f,-22.963959f},{-2.5268555f,7.4707031f,-131.83594f},{0,0,0},{0,0,0},1},
        {6.1333332f,{688.1792f,353.64746f,-43.955841f},{-2.5268555f,7.5146484f,-131.79199f},{0,0,0},{0,0,0},1},
        {6.1833334f,{745.84033f,392.77637f,-10.469757f},{-2.5708008f,7.5146484f,-131.79199f},{0,0,0},{0,0,0},1},
        {6.2333331f,{803.02197f,422.3125f,-40.403366f},{-2.6586914f,7.5366211f,-131.83594f},{0,0,0},{0,0,0},1},
        {6.2971072f,{881.104f,471.95117f,-17.98642f},{-2.7081299f,7.4761963f,-131.7041f},{0,0,0},{0,0,0},1},
        {6.3666668f,{965.0918f,518.98828f,-35.128372f},{-2.6696777f,7.5640869f,-131.64368f},{0,0,0},{0,0,0},1},
        {6.4333334f,{1042.5469f,568.25586f,-18.034973f},{-2.7191162f,7.6794434f,-131.51733f},{0,0,0},{0,0,0},1},
        {6.5022016f,{1130.9463f,621.86133f,-29.503128f},{-2.7355957f,7.5640869f,-131.64368f},{0,0,0},{0,0,0},1},
        {6.5729184f,{1226.5571f,677.51074f,-11.068512f},{-2.6147461f,7.8881836f,-131.28662f},{0,0,0},{0,0,0},1},
        {6.6544299f,{1323.395f,730.62305f,-29.184052f},{-2.7520752f,7.8497314f,-131.17126f},{0,0,0},{0,0,0},1},
        {6.7587075f,{1449.8853f,808.31543f,-7.2616272f},{-2.713623f,8.00354f,-131.09436f},{0,0,0},{0,0,0},1},
        {6.8821492f,{1601.6816f,899.07617f,-25.601278f},{-2.6586914f,8.2122803f,-130.86365f},{0,0,0},{0,0,0},1},
        {7.0247955f,{1780.2124f,1005.7754f,-4.4920959f},{-2.7081299f,8.3111572f,-130.60547f},{0,0,0},{0,0,0},1},
        {7.1830096f,{1975.8174f,1121.2461f,-9.7497559f},{-2.6531982f,8.5638428f,-130.39673f},{0,0,0},{0,0,0},1},
        {7.3423648f,{2173.6763f,1239.5537f,-1.149231f},{-2.5378418f,8.838501f,-130.07813f},{0,0,0},{0,0,0},2}
    };
    unsigned index = 0;
    while (index + 2 < sizeof(keys) / sizeof(keys[0]) && time >= keys[index + 1].time) index++;
    const float span = keys[index + 1].time - keys[index].time;
    const float fraction = fminf(1.0f, fmaxf(0.0f, (time - keys[index].time) / span));
    const float blend = keys[index].mode == 0 ? 0 : keys[index].mode == 1 ? fraction :
                        fraction * fraction * (3.0f - 2.0f * fraction);
    const float leave = keys[index].mode == 2 ? span * fraction * (fraction - 1) * (fraction - 1) : 0;
    const float arrive = keys[index].mode == 2 ? span * fraction * fraction * (fraction - 1) : 0;
    float position[3], rotation[3];
    for (int axis = 0; axis < 3; axis++) {
        position[axis] = keys[index].position[axis] + blend * (keys[index + 1].position[axis] - keys[index].position[axis]) +
                         leave * keys[index].position_tangent[axis] + arrive * keys[index + 1].position_tangent[axis];
        rotation[axis] = keys[index].rotation[axis] + blend * (keys[index + 1].rotation[axis] - keys[index].rotation[axis]) +
                         leave * keys[index].rotation_tangent[axis] + arrive * keys[index + 1].rotation_tangent[axis];
    }
    const float unit = 6.283185307f / 65536.0f, degrees = 0.017453293f;
    const float yaw = -3031 * unit, pitch = -570 * unit;
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    const float basis[3][3] = {{cp * cy, cp * sy, sp}, {-sy, cy, 0}, {-sp * cy, -sp * sy, cp}};
    const float origin[3] = {-377, -14945.5f, 54};
    for (int axis = 0; axis < 3; axis++)
        camera->pos[axis] = origin[axis] + position[0] * basis[0][axis] + position[1] * basis[1][axis] + position[2] * basis[2][axis];
    /* RelativeToInitial: the key's rotation within the CameraActor's frame. */
    float initial[3][3], key[3][3], world[3][3], rotator[3];
    story_rotation((float[3]){pitch, yaw, 0}, initial);
    story_rotation((float[3]){rotation[1] * degrees, rotation[2] * degrees, rotation[0] * degrees}, key);
    story_mul3(key, initial, world);
    story_rotator(world, rotator);
    camera->pitch = rotator[0], camera->yaw = rotator[1], camera->roll = -rotator[2];
    return 1.0f / tanf(45.0f * 0.0087266463f);
}

#endif