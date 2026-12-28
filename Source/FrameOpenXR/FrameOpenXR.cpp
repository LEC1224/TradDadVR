#include "IOpenXRExtensionPlugin.h"
#include "IOpenXRHMDModule.h"
#include "OpenXRCore.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "Engine/Engine.h"
#include "IOpenXRHMD.h"
#include "IXRTrackingSystem.h"
#include "FrameExit.h"

// Register before OpenXR enumerates its extensions, without loading gameplay
// or any of its assets during PostConfigInit.
class FFrameOpenXRModule final : public IModuleInterface, public IOpenXRExtensionPlugin
{
public:
	virtual void StartupModule() override { RegisterOpenXRExtensionModularFeature(); }
	virtual void ShutdownModule() override { UnregisterOpenXRExtensionModularFeature(); }
	virtual FString GetDisplayName() override { return TEXT("FrameOpenXR"); }

	// The Touch compatibility mapping sends Menu to the left View button.
	// Use the native Frame profile so the right Menu button is distinct
	// from both View and the Steam system buttons.
	static constexpr const char* FrameExtension = "XR_VALVE_frame_controller_interaction";
	virtual bool GetOptionalExtensions(TArray<const ANSICHAR*>& Names) override
	{
		Names.Add(FrameExtension);
		return true;
	}

	virtual bool GetInteractionProfiles(XrInstance Instance, TArray<FString>& Prefixes,
		TArray<XrPath>& Paths, TArray<bool>& Haptics) override
	{
		if (!IOpenXRHMDModule::Get().IsExtensionEnabled(ANSI_TO_TCHAR(FrameExtension))) return false;
		Prefixes.Add(TEXT("SteamFrame"));
		Paths.Add(FOpenXRPath("/interaction_profiles/valve/frame_controller_valve"));
		Haptics.Add(true);
		UE_LOG(LogTemp, Display, TEXT("FrameOpenXR: binding native Frame controllers with right Menu"));
		return true;
	}

	virtual bool GetInputKeyOverrides(TArray<FInputKeyOpenXRProperties>& Out) override
	{
		if (!IOpenXRHMDModule::Get().IsExtensionEnabled(ANSI_TO_TCHAR(FrameExtension))) return false;
		// UE skips its usual path generation for an overridden key. Suggest
		// both profiles so switching to native input retains every action.
		auto Bind = [&](FString Key, FString Path, FString FramePath = FString())
		{
			Key = TEXT("OculusTouch_") + Key;
			Out.Add({Key, TEXT("OculusTouch"), Path});
			Out.Add({Key, TEXT("SteamFrame"), FramePath.IsEmpty() ? Path : FramePath});
		};
		Bind(TEXT("Left_Menu_Click"), TEXT("/user/hand/left/input/menu/click"), TEXT("/user/hand/right/input/menu/click"));
		Bind(TEXT("Right_A_Click"), TEXT("/user/hand/right/input/a/click"));
		Bind(TEXT("Right_B_Click"), TEXT("/user/hand/right/input/b/click"));
		for (const FString& Side : {FString(TEXT("Left")), FString(TEXT("Right"))})
		{
			const FString Root = TEXT("/user/hand/") + Side.ToLower() + TEXT("/input/");
			Bind(Side + TEXT("_Grip_Axis"), Root + TEXT("squeeze/value"));
			Bind(Side + TEXT("_Trigger_Axis"), Root + TEXT("trigger/value"));
			Bind(Side + TEXT("_Thumbstick_X"), Root + TEXT("thumbstick/x"));
			Bind(Side + TEXT("_Thumbstick_Y"), Root + TEXT("thumbstick/y"));
		}
		return true;
	}

	virtual void OnEvent(XrSession Session, const XrEventDataBaseHeader* Event) override
	{
		if (!Session) return;
		if (Event->type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)
		{
			const auto& Change = *reinterpret_cast<const XrEventDataSessionStateChanged*>(Event);
			if (Change.session != Session ||
				(Change.state != XR_SESSION_STATE_EXITING && Change.state != XR_SESSION_STATE_LOSS_PENDING)) return;
		}
		else if (Event->type != XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) return;

		// UE 5.9 flushes Vulkan submission on teardown, but pending GPU
		// payloads can still hold swapchains. Retire them before xrDestroySession
		// invalidates the Frame's FDM layer. Do this while handling the event,
		// before OpenXR takes the session write lock in OnDestroySession.
		ENQUEUE_RENDER_COMMAND(DrainFrameSwapchains)([](FRHICommandListImmediate& Commands)
		{
			Commands.SubmitAndBlockUntilGPUIdle();
		});
		FlushRenderingCommands();
		UE_LOG(LogTemp, Display, TEXT("FrameOpenXR: GPU work drained before session destruction"));
	}
};

IMPLEMENT_MODULE(FFrameOpenXRModule, FrameOpenXR)

bool FrameOpenXR::RequestExit(const TCHAR* Source)
{
	IOpenXRHMD* XR = GEngine && GEngine->XRSystem.IsValid() ? GEngine->XRSystem->GetIOpenXRHMD() : nullptr;
	if (!XR || !XR->IsRunning() || !XR->GetSession())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s needs a running OpenXR session"), Source);
		return false;
	}
	const XrResult Result = OpenXRDynamicAPI::xrRequestExitSession(XR->GetSession());
	UE_LOG(LogTemp, Display, TEXT("%s xrRequestExitSession returned %d"), Source, int32(Result));
	return XR_SUCCEEDED(Result);
}

#if !UE_BUILD_SHIPPING
#include "Containers/Ticker.h"

// Exercise the runtime's STOPPING -> EXITING sequence. A console "quit" or
// Android force-stop bypasses the OpenXR events we need to test on Lepton.
static FAutoConsoleCommand TestFrameExit(
	TEXT("TradDadVR.TestXRExit"),
	TEXT("Request an OpenXR session exit after startup (closes the game)."),
	FConsoleCommandDelegate::CreateLambda([]
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			FrameOpenXR::RequestExit(TEXT("TestXRExit"));
			return false;
		}), 4.f);
	}));
#endif
