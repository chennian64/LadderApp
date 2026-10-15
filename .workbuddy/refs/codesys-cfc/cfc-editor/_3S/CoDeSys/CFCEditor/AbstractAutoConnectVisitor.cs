#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class AbstractAutoConnectVisitor : AbstractCFCItemVisitor
{
	protected GfxEdAdapter _adapter;

	protected LList<ICFCPin> _allPins = new LList<ICFCPin>();

	protected LList<ICFCPin> _selectedPins = new LList<ICFCPin>();

	protected LDictionary<ICFCPin, object> _connectedInputPins = new LDictionary<ICFCPin, object>();

	protected override void DoAction(ICFCPin item)
	{
		_allPins.Add(item);
		if (IsSelected(item))
		{
			_selectedPins.Add(item);
		}
	}

	protected override void DoAction(ICFCConnection item)
	{
		if (item.DestinationPin != null)
		{
			_connectedInputPins[item.DestinationPin] = null;
		}
	}

	private bool IsSelected(ICFCPin pin)
	{
		Debug.Assert(pin != null);
		for (GfxCell gfxCell = _adapter.GetCellForItem(((ICFCItem)pin).Id); gfxCell != null; gfxCell = gfxCell.Parent)
		{
			if (gfxCell.Selected)
			{
				return true;
			}
		}
		return false;
	}
}
