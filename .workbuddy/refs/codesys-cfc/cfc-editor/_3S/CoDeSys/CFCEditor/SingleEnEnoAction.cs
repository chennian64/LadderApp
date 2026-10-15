#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class SingleEnEnoAction
{
	private IHost _host;

	private long _nItemId;

	private bool _bEnEno;

	private ICFCPin _enPin;

	private ICFCPin _enoPin;

	private ICFCText _enText;

	private ICFCText _enoText;

	private ICFCConnection[] _connections;

	public SingleEnEnoAction(IHost host, ICFCElement element, bool bEnEno)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		if (!element.HasEnEno)
		{
			throw new ArgumentException("The specified element does not understand EN/ENO.");
		}
		_host = host;
		_nItemId = ((ICFCItem)element).Id;
		_bEnEno = bEnEno;
		if (_bEnEno)
		{
			if (element.EnEno)
			{
				throw new InvalidOperationException("The specified element has already got the EN/ENO flag.");
			}
			_enPin = APEnvironment.CreateCFCInputPin();
			_enoPin = APEnvironment.CreateCFCOutputPin();
			_enText = APEnvironment.CreateCFCText();
			_enoText = APEnvironment.CreateCFCText();
			Debug.Assert(_enPin != null);
			Debug.Assert(_enoPin != null);
			Debug.Assert(_enText != null);
			Debug.Assert(_enoText != null);
			_enText.Text = "EN";
			_enText.Modifiable = false;
			_enoText.Text = "ENO";
			_enoText.Modifiable = false;
			_connections = (ICFCConnection[])(object)new ICFCConnection[0];
			return;
		}
		if (!element.EnEno)
		{
			throw new InvalidOperationException("The specified element does not have the EN/ENO flag yet.");
		}
		ref ICFCPin enPin = ref _enPin;
		ICFCItem obj = element.Inputs[0];
		enPin = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		ref ICFCPin enoPin = ref _enoPin;
		ICFCItem obj2 = element.Outputs[0];
		enoPin = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
		ref ICFCText enText = ref _enText;
		ICFCItem obj3 = element.Texts[0];
		enText = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
		ref ICFCText enoText = ref _enoText;
		ICFCItem obj4 = element.Texts[element.Inputs.Count];
		enoText = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
		Debug.Assert(_enPin != null);
		Debug.Assert(_enoPin != null);
		Debug.Assert(_enText != null);
		Debug.Assert(_enoText != null);
		LList<ICFCConnection> lList = new LList<ICFCConnection>();
		lList.AddRange(Common.GetAssociatedConnections(host.ImplementationObject, _enPin));
		lList.AddRange(Common.GetAssociatedConnections(host.ImplementationObject, _enoPin));
		_connections = lList.ToArray();
	}

	public void Redo(ICFCImplementationObject implObj)
	{
		if (_bEnEno)
		{
			SetEnEno(implObj);
		}
		else
		{
			ResetEnEno(implObj);
		}
	}

	public void Undo(ICFCImplementationObject implObj)
	{
		if (_bEnEno)
		{
			ResetEnEno(implObj);
		}
		else
		{
			SetEnEno(implObj);
		}
	}

	private void SetEnEno(ICFCImplementationObject implObj)
	{
		Debug.Assert(implObj != null);
		ICFCItem obj = implObj.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		val.Inputs.Insert(0, (ICFCItem)(object)AbstractAction.CreateCloneOfPrototypeItem<ICFCPin>(_enPin, implObj, bAlwaysAssignNewIds: false));
		val.Outputs.Insert(0, (ICFCItem)(object)AbstractAction.CreateCloneOfPrototypeItem<ICFCPin>(_enoPin, implObj, bAlwaysAssignNewIds: false));
		val.Texts.Insert(0, (ICFCItem)(object)AbstractAction.CreateCloneOfPrototypeItem<ICFCText>(_enText, implObj, bAlwaysAssignNewIds: false));
		val.Texts.Insert(val.Inputs.Count, (ICFCItem)(object)AbstractAction.CreateCloneOfPrototypeItem<ICFCText>(_enoText, implObj, bAlwaysAssignNewIds: false));
		val.EnEno = true;
		ICFCConnection[] connections = _connections;
		foreach (ICFCConnection prototypeItem in connections)
		{
			implObj.Items.Add((ICFCItem)(object)AbstractAction.CreateCloneOfPrototypeItem<ICFCConnection>(prototypeItem, implObj, bAlwaysAssignNewIds: false));
		}
		RemoveConnections(implObj, val);
	}

	private static void RemoveConnections(ICFCImplementationObject implObj, ICFCElement element)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected O, but got Unknown
		if (implObj is ICFCRoutingImplementationObject)
		{
			Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)implObj, element);
		}
	}

	private void ResetEnEno(ICFCImplementationObject implObj)
	{
		Debug.Assert(implObj != null);
		ICFCItem obj = implObj.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		val.Inputs.Remove((ICFCItem)(object)_enPin);
		val.Outputs.Remove((ICFCItem)(object)_enoPin);
		val.Texts.Remove((ICFCItem)(object)_enText);
		val.Texts.Remove((ICFCItem)(object)_enoText);
		val.EnEno = false;
		RemoveConnections(implObj, val);
		ICFCConnection[] connections = _connections;
		foreach (ICFCConnection val2 in connections)
		{
			((ICFCItem)val2).OwningList.Remove((ICFCItem)(object)val2);
		}
	}
}
