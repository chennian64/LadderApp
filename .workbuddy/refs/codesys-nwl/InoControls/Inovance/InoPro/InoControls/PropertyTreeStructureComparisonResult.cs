using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class PropertyTreeStructureComparisonResult
{
	private LList<PropertyNode> _insertedNodes = new LList<PropertyNode>();

	private LList<PropertyNode> _removedNodes = new LList<PropertyNode>();

	public IEnumerable<PropertyNode> InsertedNodes => _insertedNodes;

	public IEnumerable<PropertyNode> RemovedNodes => _removedNodes;

	internal void AddInserted(PropertyNode node)
	{
		_insertedNodes.Add(node);
	}

	internal void AddRemoved(PropertyNode node)
	{
		_removedNodes.Add(node);
	}
}
