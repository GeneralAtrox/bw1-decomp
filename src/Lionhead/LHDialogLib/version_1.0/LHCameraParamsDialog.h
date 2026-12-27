#ifndef BW1_DECOMP_LH_CAMERA_PARAMS_DIALOG_INCLUDED_H
#define BW1_DECOMP_LH_CAMERA_PARAMS_DIALOG_INCLUDED_H

#include "resource.h"

#include <re_common.h>

class CLHCameraParamsDialog : public CDialog
{
public:
	// BW1W120 100013d0 BW1M119 null
	CLHCameraParamsDialog(CWnd* parent = NULL);

	// BW1W120 100015c0 BW1M119 null
	void InitParam(int index, char* name, int value);
	// BW1W120 10001720 BW1M119 null
	int GetValue(int index);

	enum
	{
		IDD = IDD_CAMERA_PARAMS_DIALOG
	};

	bool32_t SavePressed;
	bool32_t LoadPressed;
	bool32_t ResetPressed;

protected:
	// BW1W120 10001520 BW1M119 null
	virtual void DoDataExchange(CDataExchange* exchange);
	// BW1W120 100018a0 BW1M119 null
	virtual void OnOK();
	// BW1W120 100018d0 BW1M119 null
	virtual void OnCancel();

	// BW1W120 100017b0 BW1M119 null
	afx_msg void OnSave();
	// BW1W120 100017f0 BW1M119 null
	afx_msg void OnLoad();
	// BW1W120 10001830 BW1M119 null
	afx_msg void OnReset();
	// BW1W120 10001870 BW1M119 null
	afx_msg void OnClose();

	// BW1W120 10001550
	// BW1W120 10001580
	DECLARE_MESSAGE_MAP()
};

#endif /* BW1_DECOMP_LH_CAMERA_PARAMS_DIALOG_INCLUDED_H */
