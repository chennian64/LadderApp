using System;

namespace Inovance.InoPro.InoControls;

public interface IPropertyModelProvider4 : IPropertyModelProvider3, IPropertyModelProvider2, IPropertyModelProvider
{
	string GetTopmostNode(Guid persistenceGuid);

	void SetTopmostNode(Guid persistenceGuid, string stUniqueIdentifier);
}
