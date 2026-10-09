using System.Collections.Generic;

namespace Inovance.InoPro.InoControls;

public interface IUiaVisibleContentProvider
{
	Dictionary<string, string> GetSerializedRepresentation();
}
