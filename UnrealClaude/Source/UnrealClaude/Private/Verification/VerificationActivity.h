// Copyright Natali Caggiano. MIT license; fork additions.
#pragma once

// Accessed exclusively on the editor game thread.
struct FVerificationActivity
{
	bool bAutomationBusy = false;
	bool bPIELifecycleBusy = false;
	bool bRenderMeasurementBusy = false;
};
