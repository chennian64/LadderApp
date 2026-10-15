using System;
using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class OverlappingPinVisitor : AbstractAutoConnectVisitor
{
	private ICFCPin[] _overlappingPins;

	private LDictionary<Point, LHashSet<ICFCPin>> _locations = new LDictionary<Point, LHashSet<ICFCPin>>();

	public ICFCPin[] OverlappingPins => _overlappingPins;

	public OverlappingPinVisitor(GfxEdAdapter adapter)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
	}

	protected override void DoActionFinal(ICFCImplementationObject impl)
	{
		CheckPins();
	}

	protected override void DoAction(ICFCConnection item)
	{
		base.DoAction(item);
		if (item.SourcePin != null)
		{
			_connectedInputPins[item.SourcePin] = null;
		}
	}

	private void CheckPins()
	{
		LList<ICFCPin> lList = new LList<ICFCPin>();
		LDictionary<Point, ICFCPin> lDictionary = new LDictionary<Point, ICFCPin>();
		foreach (ICFCPin allPin in _allPins)
		{
			GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)allPin).Id);
			if (cellForItem != null && !lDictionary.ContainsKey(cellForItem.AbsoluteLocation))
			{
				lDictionary[cellForItem.AbsoluteLocation] = allPin;
			}
			else
			{
				if (cellForItem == null)
				{
					continue;
				}
				if (_locations.TryGetValue(cellForItem.AbsoluteLocation, out var value))
				{
					if (!value.Contains(allPin))
					{
						value.Add(allPin);
					}
				}
				else
				{
					value = new LHashSet<ICFCPin>();
					value.Add(allPin);
					value.Add(lDictionary[cellForItem.AbsoluteLocation]);
					_locations[cellForItem.AbsoluteLocation] = value;
				}
			}
		}
		foreach (KeyValuePair<Point, LHashSet<ICFCPin>> location in _locations)
		{
			foreach (ICFCPin item in location.Value)
			{
				if (item != null && _adapter.GetCellForItem(((ICFCItem)item).Id) != null && !_connectedInputPins.ContainsKey(item))
				{
					lList.Add(item);
				}
			}
		}
		_overlappingPins = lList.ToArray();
	}
}
