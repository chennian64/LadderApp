using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CellsClipboardContentCollector : AbstractClipboardContentCollector
{
	private GfxEdAdapter _adapter;

	internal CellsClipboardContentCollector(GfxEdAdapter adapter)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
	}

	protected override bool IsSelected(ICFCElement element)
	{
		return _adapter.GetCellForItem(((ICFCItem)element).Id)?.Selected ?? false;
	}

	protected override bool IsSelected(ICFCPage page)
	{
		return false;
	}
}
