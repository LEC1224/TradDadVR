#include "IOpenXRExtensionPlugin.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "RHICommandList.h"

// Register before OpenXR enumerates its extensions, without loading gameplay
// or any of its assets during PostConfigInit.
class FFrameOpenXRModule final : public IModuleInterface, public IOpenXRExtensionPlugin
{
public:
	virtual void StartupModule() override { RegisterOpenXRExtensionModularFeature(); }
	virtual void ShutdownModule() override { UnregisterOpenXRExtensionModularFeature(); }
	virtual FString GetDisplayName() override { return TEXT("FrameOpenXR"); }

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

#if !UE_BUILD_SHIPPING
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "IOpenXRHMD.h"
#include "IXRTrackingSystem.h"
#include "OpenXRCore.h"

// Exercise the runtime's STOPPING -> EXITING sequence. A console "quit" or
// Android force-stop bypasses the OpenXR events we need to test on Lepton.
static FAutoConsoleCommand TestFrameExit(
	TEXT("TradDadVR.TestXRExit"),
	TEXT("Request an OpenXR session exit after startup (closes the game)."),
	FConsoleCommandDelegate::CreateLambda([]
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			IOpenXRHMD* XR = GEngine && GEngine->XRSystem.IsValid() ? GEngine->XRSystem->GetIOpenXRHMD() : nullptr;
			if (!XR || !XR->IsRunning() || !XR->GetSession())
			{
				UE_LOG(LogTemp, Error, TEXT("TestXRExit needs a running OpenXR session"));
				return false;
			}
			const XrResult Result = OpenXRDynamicAPI::xrRequestExitSession(XR->GetSession());
			UE_LOG(LogTemp, Display, TEXT("TestXRExit xrRequestExitSession returned %d"), int32(Result));
			return false;
		}), 4.f);
	}));
#endif
