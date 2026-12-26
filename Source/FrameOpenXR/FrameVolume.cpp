#include "Android/AndroidJavaEnv.h"
#include "Async/Async.h"
#include "CoreGlobals.h"

// UE 5.9 calls FApp::GetCurrentTime inside its native volumeChanged.
// Keep the engine's volume state and timestamp, but deliver media broadcasts
// on the game thread. Never capture the broadcast thread's JNI references.
extern "C" JNIEXPORT void JNICALL Java_com_epicgames_unreal_VolumeReceiver_queueRefresh(JNIEnv*, jclass)
{
	if (IsEngineExitRequested() || !FTaskGraphInterface::IsRunning()) return;
	AsyncTask(ENamedThreads::GameThread, []
	{
		if (IsEngineExitRequested()) return;
		JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
		if (!Env) return;
		FScopedJavaObject<jclass> Receiver(AndroidJavaEnv::FindJavaClass("com/epicgames/unreal/VolumeReceiver"));
		if (!Receiver) return;
		const jmethodID Refresh = Env->GetStaticMethodID(*Receiver, "refresh", "()V");
		if (Refresh) Env->CallStaticVoidMethod(*Receiver, Refresh);
		AndroidJavaEnv::CheckJavaException();
	});
}
