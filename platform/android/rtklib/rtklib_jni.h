#ifndef RTKLIB_JNI_H
#define RTKLIB_JNI_H

#include <jni.h>

#ifdef __cplusplus
extern "C" {
#endif

JNIEXPORT jint JNICALL Java_cn_zpyzs_rtkapp_RtkEngineNative_init(JNIEnv *env, jobject thiz, jint mode, jdouble elMask, jint nFreq);
JNIEXPORT jint JNICALL Java_cn_zpyzs_rtkapp_RtkEngineNative_inputRtcm(JNIEnv *env, jobject thiz, jbyteArray data, jint len);
JNIEXPORT jint JNICALL Java_cn_zpyzs_rtkapp_RtkEngineNative_processEpoch(JNIEnv *env, jobject thiz, jobject obsArray);
JNIEXPORT jboolean JNICALL Java_cn_zpyzs_rtkapp_RtkEngineNative_getSolution(JNIEnv *env, jobject thiz, jobject solArray);
JNIEXPORT void JNICALL Java_cn_zpyzs_rtkapp_RtkEngineNative_destroy(JNIEnv *env, jobject thiz);

#ifdef __cplusplus
}
#endif

#endif // RTKLIB_JNI_H
