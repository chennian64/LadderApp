using System.Collections.Generic;

namespace Inovance.InoPro.InoControls.Common;

public interface IDialogStateExtension
{
	Dictionary<string, string> GetAdditionalSettings();

	void SetAdditionalSettings(Dictionary<string, string> settings);
}
