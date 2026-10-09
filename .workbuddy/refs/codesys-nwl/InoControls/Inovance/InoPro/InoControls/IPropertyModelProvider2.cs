using System;

namespace Inovance.InoPro.InoControls;

public interface IPropertyModelProvider2 : IPropertyModelProvider
{
	PropertyNodeExpansionType ExpansionType { get; }

	Guid PersistenceGuid { get; }

	string[] GetExpandedNodes(Guid persistenceGuid);

	void SetExpandedNodes(Guid persistenceGuid, string[] expandedNodes);
}
