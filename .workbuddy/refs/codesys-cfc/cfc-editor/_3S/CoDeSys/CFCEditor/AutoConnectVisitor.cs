#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class AutoConnectVisitor : AbstractAutoConnectVisitor
{
	private ICFCConnection[] _autoConnections;

	public ICFCConnection[] AutoConnections => _autoConnections;

	public AutoConnectVisitor(GfxEdAdapter adapter)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
	}

	protected override void DoActionFinal(ICFCImplementationObject impl)
	{
		CreateAutoConnections();
	}

	private void CreateAutoConnections()
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Invalid comparison between Unknown and I4
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Invalid comparison between Unknown and I4
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a1: Invalid comparison between Unknown and I4
		//IL_00b1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b7: Invalid comparison between Unknown and I4
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ab: Invalid comparison between Unknown and I4
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Invalid comparison between Unknown and I4
		//IL_0179: Unknown result type (might be due to invalid IL or missing references)
		//IL_017f: Invalid comparison between Unknown and I4
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		foreach (ICFCPin selectedPin in _selectedPins)
		{
			if ((int)selectedPin.Direction != 1 && _connectedInputPins.ContainsKey(selectedPin))
			{
				continue;
			}
			GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)selectedPin).Id);
			if (cellForItem == null)
			{
				continue;
			}
			Point point = _adapter.PixelToGrid(cellForItem.AbsoluteLocation);
			foreach (ICFCPin allPin in _allPins)
			{
				if (((int)allPin.Direction != 1 && _connectedInputPins.ContainsKey(allPin)) || ((int)selectedPin.Direction == 1 && (int)allPin.Direction == 1) || ((int)selectedPin.Direction != 1 && (int)allPin.Direction != 1))
				{
					continue;
				}
				GfxCell cellForItem2 = _adapter.GetCellForItem(((ICFCItem)allPin).Id);
				if (cellForItem2 == null)
				{
					continue;
				}
				Point point2 = _adapter.PixelToGrid(cellForItem2.AbsoluteLocation);
				if (point.Y == point2.Y && Math.Abs(point.X - point2.X) < 1)
				{
					ICFCConnection val = APEnvironment.CreateCFCConnection();
					Debug.Assert(val != null);
					if (cellForItem is CFCPinCell && ((CFCPinCell)cellForItem).PretendsToBeConnected)
					{
						((CFCPinCell)cellForItem).PretendsToBeConnected = false;
					}
					if (cellForItem2 is CFCPinCell && ((CFCPinCell)cellForItem2).PretendsToBeConnected)
					{
						((CFCPinCell)cellForItem2).PretendsToBeConnected = false;
					}
					if ((int)selectedPin.Direction == 1)
					{
						val.SourcePin = selectedPin;
						val.DestinationPin = allPin;
					}
					else
					{
						val.SourcePin = allPin;
						val.DestinationPin = selectedPin;
					}
					lList.Add(val);
					break;
				}
			}
		}
		_autoConnections = lList.ToArray();
	}
}
