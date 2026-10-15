using System;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ResetOverlappingPinVisitor : AbstractAutoConnectVisitor
{
	private ICFCPin[] _resetPins;

	public ICFCPin[] ResetPins => _resetPins;

	public ResetOverlappingPinVisitor(GfxEdAdapter adapter)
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

	private void CheckPins()
	{
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Invalid comparison between Unknown and I4
		//IL_00ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c0: Invalid comparison between Unknown and I4
		//IL_00e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e6: Invalid comparison between Unknown and I4
		//IL_0101: Unknown result type (might be due to invalid IL or missing references)
		//IL_0107: Invalid comparison between Unknown and I4
		//IL_00f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fb: Invalid comparison between Unknown and I4
		//IL_0116: Unknown result type (might be due to invalid IL or missing references)
		//IL_011c: Invalid comparison between Unknown and I4
		bool flag = false;
		LList<ICFCPin> lList = new LList<ICFCPin>();
		foreach (ICFCPin allPin in _allPins)
		{
			flag = false;
			if (!(_adapter.GetCellForItem(((ICFCItem)allPin).Id) is CFCPinCell cFCPinCell) || (cFCPinCell != null && !cFCPinCell.PretendsToBeConnected))
			{
				continue;
			}
			if ((int)allPin.Direction != 1 && _connectedInputPins.ContainsKey(allPin))
			{
				lList.Add(allPin);
				continue;
			}
			Point point = _adapter.PixelToGrid(cFCPinCell.AbsoluteLocation);
			for (int i = 0; i < _allPins.Count; i++)
			{
				if (((ICFCItem)_allPins[i]).Id == ((ICFCItem)allPin).Id || ((int)_allPins[i].Direction != 1 && _connectedInputPins.ContainsKey(_allPins[i])) || ((int)allPin.Direction == 1 && (int)_allPins[i].Direction == 1) || ((int)allPin.Direction != 1 && (int)_allPins[i].Direction != 1))
				{
					continue;
				}
				GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)_allPins[i]).Id);
				if (cellForItem != null)
				{
					Point point2 = _adapter.PixelToGrid(cellForItem.AbsoluteLocation);
					if (point.Y == point2.Y && Math.Abs(point.X - point2.X) < 1)
					{
						flag = true;
						break;
					}
				}
			}
			if (!flag)
			{
				lList.Add(allPin);
			}
		}
		_resetPins = lList.ToArray();
	}
}
