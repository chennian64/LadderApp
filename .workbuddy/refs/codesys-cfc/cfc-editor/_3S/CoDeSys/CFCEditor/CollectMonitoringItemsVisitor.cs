using System;
using System.Collections.Generic;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CollectMonitoringItemsVisitor : AbstractCFCItemVisitor
{
	private LList<ICFCElement> _inputList = new LList<ICFCElement>();

	private LList<ICFCElement> _outputList = new LList<ICFCElement>();

	private LList<ICFCElement> _boxList = new LList<ICFCElement>();

	public IEnumerable<ICFCElement> InputElements => _inputList;

	public IEnumerable<ICFCElement> OutputElements => _outputList;

	public IEnumerable<ICFCElement> BoxElements => _boxList;

	protected override bool DoAction(ICFCElement item)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)item).Guid;
		if (guid == APEnvironment.CFCInputElementTypeGuid)
		{
			_inputList.Add(item);
		}
		else if (guid == APEnvironment.CFCOutputElementTypeGuid)
		{
			_outputList.Add(item);
		}
		else if (guid == APEnvironment.CFCBoxElementTypeGuid)
		{
			_boxList.Add(item);
		}
		return true;
	}
}
