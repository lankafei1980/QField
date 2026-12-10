/*------------------------------------------------------------------------------
* rtklib_jni.c : JNI bridge for RTKLIB demo5 b34L software RTK engine
*
* Exposes a minimal RTKLIB session (init / RTCM input / epoch solve / solution
* readout) to the Java layer (cn.zpyzs.rtkapp.RtkEngineNative).
*
* RTKLIB API (demo5 b34L, verified against src/rtklib.h):
*   void rtkinit(rtk_t *rtk, const prcopt_t *opt)          -- rtklib.h:1845
*   void rtkfree(rtk_t *rtk)                               -- rtklib.h:1846
*   int  rtkpos(rtk_t *rtk, const obsd_t *obs, int nobs,
*               const nav_t *nav)                          -- rtklib.h:1847
*   int  init_rtcm(rtcm_t *rtcm)                           -- rtklib.h:1730
*   void free_rtcm(rtcm_t *rtcm)                           -- rtklib.h:1731
*   int  input_rtcm3(rtcm_t *rtcm, uint8_t data)           -- rtklib.h:1733
*
* Data flow (mirrors rtksvr.c decoderaw + update_svr):
*   RTCM3 (NTRIP corrections) -> input_rtcm3() -> rtcm_t.nav (ephemeris/clock)
*                              -> rtcm_t.obs  (MSM observations, if present)
*   Phone GNSS observations   -> obsd_t array -> rtkpos(rtk, obs, nobs, nav)
*   rtkpos() merges nav from rtcm_t into rtk->nav internally? No —
*   rtksvr.c does it manually in update_eph/update_ionutc. We do the same:
*   after input_rtcm3(), if ret==2 (ephemeris), merge rtcm->nav.eph into
*   g_session.nav. If ret==9 (ion/utc), merge into g_session.nav.
*
* Solution status (sol_t.stat, SOLQ_*):
*   SOLQ_NONE=0, SOLQ_FIX=1, SOLQ_FLOAT=2, SOLQ_SBAS=3,
*   SOLQ_DGPS=4, SOLQ_SINGLE=5, SOLQ_PPP=6, SOLQ_DR=7      -- rtklib.h:406-413
*
* rtk_t fields used: rtk.sol (sol_t), rtk.nav (nav_t)
*   sol_t: rr[6] (x,y,z,vx,vy,vz or e,n,u,ve,vn,vu), stat, ns, age, ratio
*   sol_t.type: 0=xyz-ecef, 1=enu-baseline
*
* Reference: rtklibexplorer/RTKLIB@b34L src/rtklib.h + src/rtksvr.c (BSD 2-clause)
*            clrsrc/smartphone-rtk rtklib_jni.c (GPL-3, ideas only)
*            taroz/Smartphone-GNSS-Booster android-rtcm-streamer (MIT, JNI packaging)
------------------------------------------------------------------------------*/
#include <jni.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>
#include <android/log.h>
#include "rtklib_jni.h"
#include "src/rtklib.h"

#define LOG_TAG "RTKEngine"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

/* max observation records per epoch (32 sats * 3 freqs + margin) */
#define MAX_OBS 128

typedef struct {
    rtk_t rtk;
    nav_t nav;
    rtcm_t rtcm;
    int rtcm_ready;
    int initialized;
} rtk_session_t;

static rtk_session_t g_session = {0};
static pthread_mutex_t g_session_mutex = PTHREAD_MUTEX_INITIALIZER;

/* ----------------------------------------------------------------------------
 * Merge ephemeris from rtcm->nav into session nav (mirrors rtksvr.c update_eph)
 * -------------------------------------------------------------------------- */
static void merge_eph(nav_t *dst, const nav_t *src, int ephsat, int ephset)
{
    eph_t *eph1, *eph2;
    int prn;

    if (satsys(ephsat, &prn) != SYS_GLO) {
        eph1 = src->eph + ephsat - 1 + MAXSAT * ephset;  /* received */
        eph2 = dst->eph + ephsat - 1 + MAXSAT * ephset;  /* current  */
        if (eph2->ttr.time == 0) {
            *eph2 = *eph1;
        }
    } else {
        geph_t *geph1 = src->geph + prn - 1;
        geph_t *geph2 = dst->geph + prn - 1;
        if (geph2->tof.time == 0) {
            *geph2 = *geph1;
        }
    }
}

/* ----------------------------------------------------------------------------
 * Merge ion/utc parameters from rtcm->nav into session nav
 * (mirrors rtksvr.c update_ionutc)
 * -------------------------------------------------------------------------- */
static void merge_ionutc(nav_t *dst, const nav_t *src)
{
    /* UTC parameters (fixed-size arrays in nav_t) */
    matcpy(dst->utc_gps, src->utc_gps, 8, 1);
    matcpy(dst->utc_glo, src->utc_glo, 8, 1);
    matcpy(dst->utc_gal, src->utc_gal, 8, 1);
    matcpy(dst->utc_qzs, src->utc_qzs, 8, 1);
    matcpy(dst->utc_cmp, src->utc_cmp, 8, 1);
    /* Ionosphere coefficients (Klob model, fixed-size arrays) */
    matcpy(dst->ion_gps, src->ion_gps, 8, 1);
    matcpy(dst->ion_gal, src->ion_gal, 4, 1);
    matcpy(dst->ion_qzs, src->ion_qzs, 8, 1);
    matcpy(dst->ion_cmp, src->ion_cmp, 8, 1);
}

/* ----------------------------------------------------------------------------
 * Java_cn_zpyzs_rtkapp_RtkEngineNative_init
 *   mode   : PMODE_* (0=single, 2=kinematic, 3=moving-base)
 *   elMask : elevation mask (degrees)
 *   nFreq  : number of frequencies (1 or 2)
 * -------------------------------------------------------------------------- */
JNIEXPORT jint JNICALL
Java_cn_zpyzs_rtkapp_RtkEngineNative_init(JNIEnv *env, jclass clazz,
                                          jint mode, jdouble elMask, jint nFreq)
{
    (void)clazz;
    pthread_mutex_lock(&g_session_mutex);

    if (g_session.initialized) {
        LOGE("init: already initialized");
        pthread_mutex_unlock(&g_session_mutex);
        return -1;
    }

    prcopt_t prcopt = prcopt_default;

    prcopt.mode      = (int)mode;
    prcopt.nf        = (int)nFreq;
    prcopt.elmin     = (double)elMask * D2R;
    prcopt.navsys    = SYS_GPS | SYS_GLO | SYS_GAL | SYS_CMP | SYS_QZS;
    prcopt.ionoopt   = IONOOPT_BRDC;
    prcopt.tropopt   = TROPOPT_SAAS;
    prcopt.dynamics  = 1;            /* velocity model */
    prcopt.eratio[0] = 0.3;          /* Android pseudorange error model */
    prcopt.outsingle = 1;            /* single solution output */
    prcopt.glomodear = 0;            /* GLONASS AR off (conservative) */

    rtkinit(&g_session.rtk, &prcopt);

    if (init_rtcm(&g_session.rtcm) != 0) {
        LOGE("init_rtcm failed");
        rtkfree(&g_session.rtk);
        pthread_mutex_unlock(&g_session_mutex);
        return -1;
    }
    g_session.rtcm_ready = 1;

    /* initialize nav */
    memset(&g_session.nav, 0, sizeof(nav_t));
    g_session.nav.n = 0;

    g_session.initialized = 1;
    LOGI("RTK engine initialized: mode=%d nFreq=%d elMask=%.1f", mode, nFreq, elMask);

    pthread_mutex_unlock(&g_session_mutex);
    return 0;
}

/* ----------------------------------------------------------------------------
 * Java_cn_zpyzs_rtkapp_RtkEngineNative_inputRtcm
 *   data : byte array containing RTCM3 frames (may be partial)
 *   len  : valid byte count in data
 *   Returns: number of RTCM3 messages consumed, or negative on error
 *
 *   Mirrors rtksvr.c decoderaw(index=2): input_rtcm3() -> update_svr()
 *   - ret==1 (obs): ignored for now (phone provides obs; MSM obs from
 *     corrections are base-station obs, not needed for rover-only solve)
 *   - ret==2 (ephemeris): merge rtcm->nav.eph into session nav
 *   - ret==9 (ion/utc): merge rtcm->nav into session nav
 *   - ret==3 (sbas): merge sbas message
 *   - ret==7 (dgps): counted
 * -------------------------------------------------------------------------- */
JNIEXPORT jint JNICALL
Java_cn_zpyzs_rtkapp_RtkEngineNative_inputRtcm(JNIEnv *env, jclass clazz,
                                               jbyteArray data, jint len)
{
    (void)clazz;
    if (!g_session.initialized || len <= 0) return -1;

    pthread_mutex_lock(&g_session_mutex);

    jbyte *bytes = (*env)->GetByteArrayElements(env, data, NULL);
    if (!bytes) {
        pthread_mutex_unlock(&g_session_mutex);
        return -1;
    }

    int consumed = 0;
    int i;
    for (i = 0; i < len; i++) {
        int ret = input_rtcm3(&g_session.rtcm, (uint8_t)bytes[i]);
        if (ret == 1) {
            /* observation data from RTCM MSM — skip (phone provides obs) */
        }
        else if (ret == 2) {
            /* ephemeris: merge into session nav */
            merge_eph(&g_session.nav, &g_session.rtcm.nav,
                      g_session.rtcm.ephsat, g_session.rtcm.ephset);
            consumed++;
        }
        else if (ret == 9) {
            /* ion/utc parameters */
            merge_ionutc(&g_session.nav, &g_session.rtcm.nav);
            consumed++;
        }
        else if (ret == 3) {
            /* SBAS message — handled by rtkpos internally via nav */
            consumed++;
        }
        else if (ret == 7) {
            /* DGPS correction — counted, applied by rtkpos */
            consumed++;
        }
        else if (ret == 10) {
            /* SSR correction */
            consumed++;
        }
    }

    (*env)->ReleaseByteArrayElements(env, data, bytes, JNI_ABORT);

    pthread_mutex_unlock(&g_session_mutex);
    return consumed;
}

/* ----------------------------------------------------------------------------
 * Java_cn_zpyzs_rtkapp_RtkEngineNative_processEpoch
 *   obsArray : Java float[][] where each row has 8 values:
 *              [0]=time (GPST seconds of week)
 *              [1]=satellite number (prn)
 *              [2]=system (1=GPS, 2=GLO, 3=GAL, 4=QZS, 5=CMP, 6=SBA)
 *              [3]=L1 pseudorange (m)
 *              [4]=L1 carrier phase (cycles)
 *              [5]=Doppler (Hz)
 *              [6]=C/N0 (dBHz)
 *              [7]=LLI
 *   Returns: number of observations processed
 * -------------------------------------------------------------------------- */
JNIEXPORT jint JNICALL
Java_cn_zpyzs_rtkapp_RtkEngineNative_processEpoch(JNIEnv *env, jclass clazz,
                                                   jobjectArray obsArray)
{
    (void)clazz;
    if (!g_session.initialized) return -1;

    pthread_mutex_lock(&g_session_mutex);

    jsize nobs = (*env)->GetArrayLength(env, obsArray);
    if (nobs <= 0 || nobs > MAX_OBS) {
        pthread_mutex_unlock(&g_session_mutex);
        return (nobs > MAX_OBS) ? MAX_OBS : 0;
    }

    obsd_t *obs = (obsd_t *)calloc(nobs, sizeof(obsd_t));
    if (!obs) {
        pthread_mutex_unlock(&g_session_mutex);
        return -1;
    }

    int n = 0;
    for (jsize i = 0; i < nobs; i++) {
        jobject row = (*env)->GetObjectArrayElement(env, obsArray, i);
        if (!row) continue;

        jfloatArray arr = (jfloatArray)row;
        jsize alen = (*env)->GetArrayLength(env, arr);
        if (alen < 8) {
            (*env)->DeleteLocalRef(env, row);
            continue;
        }

        jfloat *vals = (*env)->GetFloatArrayElements(env, arr, NULL);
        if (!vals) {
            (*env)->DeleteLocalRef(env, row);
            continue;
        }

        obsd_t *o = &obs[n];
        memset(o, 0, sizeof(obsd_t));

        /* time: seconds of week (GPST) */
        double tow = (double)vals[0];
        o->time = gpst2time(0, (time_t)tow);
        o->time.sec = tow - (double)(time_t)tow;

        /* satellite encoding: sys in [2] (1-based), prn in [1]
         * RTKLIB sat encoding: sat = (sys_rtk << 5) | prn
         * sys_rtk: SYS_GPS=0, SYS_GLO=1, SYS_GAL=2, SYS_QZS=3, SYS_CMP=4 */
        int sys_java = (int)vals[2];  /* 1=GPS,2=GLO,3=GAL,4=QZS,5=CMP,6=SBA */
        int prn = (int)vals[1];
        int sys_rtk = sys_java - 1;   /* convert to 0-based */
        o->sat = (uint8_t)((sys_rtk << 5) | (prn & 0x1F));
        o->rcv = 0;

        /* L1 pseudorange */
        o->P[0] = (double)vals[3];
        /* L1 carrier phase */
        o->L[0] = (double)vals[4];
        /* Doppler */
        o->D[0] = vals[5];
        /* C/N0 (0.001 dBHz units in obsd_t SNR field) */
        o->SNR[0] = (uint16_t)((double)vals[6] * 1000.0);
        /* LLI */
        o->LLI[0] = (uint8_t)vals[7];
        /* frequency index */
        o->freq = 0;

        n++;

        (*env)->ReleaseFloatArrayElements(env, arr, vals, JNI_ABORT);
        (*env)->DeleteLocalRef(env, row);
    }

    if (n > 0) {
        /* rtkpos(rtk_t *rtk, const obsd_t *obs, int nobs, const nav_t *nav)
         * -- rtklib.h:1847. nav is const; rtkpos fills rtk->sol internally. */
        int ret = rtkpos(&g_session.rtk, obs, n, &g_session.nav);
        if (ret != 0) {
            LOGE("rtkpos returned %d", ret);
        }
    }

    free(obs);
    pthread_mutex_unlock(&g_session_mutex);
    return n;
}

/* ----------------------------------------------------------------------------
 * Java_cn_zpyzs_rtkapp_RtkEngineNative_getSolution
 *   solArray : Java float[8] to receive:
 *              [0]=lat (deg)   [1]=lon (deg)   [2]=hgt (m)
 *              [3]=quality (SOLQ_*: 0=none,1=fix,2=float,3=sbas,4=dgps,5=single)
 *              [4]=ns (satellites used)
 *              [5]=sdne (m, sigma east)   [6]=sdnn (m, sigma north)
 *              [7]=sdu  (m, sigma up)
 *   Returns: JNI_TRUE if solution available, JNI_FALSE otherwise
 * -------------------------------------------------------------------------- */
JNIEXPORT jboolean JNICALL
Java_cn_zpyzs_rtkapp_RtkEngineNative_getSolution(JNIEnv *env, jclass clazz,
                                                  jfloatArray solArray)
{
    (void)clazz;
    if (!g_session.initialized) return JNI_FALSE;

    pthread_mutex_lock(&g_session_mutex);

    sol_t *sol = &g_session.rtk.sol;
    if (sol->stat == SOLQ_NONE || sol->ns <= 0) {
        pthread_mutex_unlock(&g_session_mutex);
        return JNI_FALSE;
    }

    if (!solArray || (*env)->GetArrayLength(env, solArray) < 8) {
        pthread_mutex_unlock(&g_session_mutex);
        return JNI_FALSE;
    }

    jfloat *out = (*env)->GetFloatArrayElements(env, solArray, NULL);
    if (!out) {
        pthread_mutex_unlock(&g_session_mutex);
        return JNI_FALSE;
    }

    /* sol->rr[6]: {x,y,z,vx,vy,vz} (ecef) or {e,n,u,ve,vn,vu} (enu)
     * sol->type: 0=xyz-ecef, 1=enu-baseline
     * For software RTK on phone (rover-only), rtkpos typically outputs ecef.
     * Convert ecef -> geodetic using rtklib's recoord(). */
    if (sol->type == 0) {
        /* ecef -> geodetic */
        double pos[3] = {sol->rr[0], sol->rr[1], sol->rr[2]};
        double latlon[3];
        /* recoord: opt=0 ecef->geodetic, uses default WGS84 ellipsoid */
        /* ellipsoid is in rtklib.h: ellipsoid[6] = {a, f, ...} */
        /* Use the global ellipsoid from rtklib */
        ecef2pos(pos, latlon);
        out[0] = (float)(latlon[0] * R2D);  /* lat */
        out[1] = (float)(latlon[1] * R2D);  /* lon */
        out[2] = (float)latlon[2];          /* hgt */
    } else {
        /* enu: relative to base — output raw (caller converts) */
        out[0] = (float)sol->rr[0];  /* east */
        out[1] = (float)sol->rr[1];  /* north */
        out[2] = (float)sol->rr[2];  /* up */
    }

    out[3] = (float)sol->stat;   /* quality: SOLQ_FIX=1, SOLQ_FLOAT=2, SOLQ_DGPS=4, SOLQ_SINGLE=5 */
    out[4] = (float)sol->ns;     /* satellites */
    /* sigma from qr[6] = {c_xx,c_yy,c_zz,...} or {c_ee,c_nn,c_uu,...} */
    out[5] = (float)sqrtf(fabs(sol->qr[0]));  /* sdne */
    out[6] = (float)sqrtf(fabs(sol->qr[1]));  /* sdnn */
    out[7] = (float)sqrtf(fabs(sol->qr[2]));  /* sdu */

    (*env)->ReleaseFloatArrayElements(env, solArray, out, 0);

    pthread_mutex_unlock(&g_session_mutex);
    return JNI_TRUE;
}

/* ----------------------------------------------------------------------------
 * Java_cn_zpyzs_rtkapp_RtkEngineNative_destroy
 * -------------------------------------------------------------------------- */
JNIEXPORT void JNICALL
Java_cn_zpyzs_rtkapp_RtkEngineNative_destroy(JNIEnv *env, jclass clazz)
{
    (void)env; (void)clazz;
    pthread_mutex_lock(&g_session_mutex);

    if (g_session.initialized) {
        if (g_session.rtcm_ready) {
            free_rtcm(&g_session.rtcm);
            g_session.rtcm_ready = 0;
        }
        rtkfree(&g_session.rtk);
        g_session.initialized = 0;
        LOGI("RTK engine destroyed");
    }

    pthread_mutex_unlock(&g_session_mutex);
}
