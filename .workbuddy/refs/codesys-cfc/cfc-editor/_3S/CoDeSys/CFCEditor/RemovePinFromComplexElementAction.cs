#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class RemovePinFromComplexElementAction : AbstractAction
{
	private long _nItemId;

	private int _nIndex;

	private bool _bInput;

	private ICFCPin _pin;

	private ICFCText _text;

	private IList<ICFCConnection> _connections;

	private int[] _connectionIndices;

	public override string Description => string.Empty;

	public RemovePinFromComplexElementAction(IHost host, long itemId, int nIndex, bool bInput)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("element");
		}
		_nItemId = ((ICFCItem)val).Id;
		_nIndex = nIndex;
		_bInput = bInput;
		if (_bInput)
		{
			ref ICFCPin pin = ref _pin;
			ICFCItem obj = val.Inputs[nIndex];
			pin = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			Debug.Assert(_pin != null);
			ref ICFCText text = ref _text;
			ICFCItem obj2 = val.Texts[nIndex];
			text = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			Debug.Assert(_text != null);
		}
		else
		{
			ref ICFCPin pin2 = ref _pin;
			ICFCItem obj3 = val.Outputs[nIndex];
			pin2 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
			Debug.Assert(_pin != null);
			ref ICFCText text2 = ref _text;
			ICFCItem obj4 = val.Texts[val.Inputs.Count + nIndex];
			text2 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
			Debug.Assert(_text != null);
		}
		_connections = Common.GetAssociatedConnections(host.ImplementationObject, _pin);
		_connectionIndices = new int[_connections.Count];
		for (int i = 0; i < _connectionIndices.Length; i++)
		{
			_connectionIndices[i] = host.ImplementationObject.Items.IndexOf((ICFCItem)(object)_connections[i]);
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		Debug.Assert(_pin != null);
		Debug.Assert(_text != null);
		Debug.Assert(_connections != null);
		Debug.Assert(_connectionIndices != null);
		Debug.Assert(_connections.Count == _connectionIndices.Length);
		ICFCPin val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCPin>(_pin, modifiableImplementationObject, bAlwaysAssignNewIds: false);
		ICFCText val3 = AbstractAction.CreateCloneOfPrototypeItem<ICFCText>(_text, modifiableImplementationObject, bAlwaysAssignNewIds: false);
		if (_bInput)
		{
			val.Inputs.Insert(_nIndex, (ICFCItem)(object)val2);
			val.Texts.Insert(_nIndex, (ICFCItem)(object)val3);
		}
		else
		{
			val.Outputs.Insert(_nIndex, (ICFCItem)(object)val2);
			val.Texts.Insert(val.Inputs.Count + _nIndex, (ICFCItem)(object)val3);
		}
		for (int i = 0; i < _connections.Count; i++)
		{
			ICFCConnection val4 = AbstractAction.CreateCloneOfPrototypeItem<ICFCConnection>(_connections[i], modifiableImplementationObject, bAlwaysAssignNewIds: false);
			GetModifiableImplementationObject().Items.Insert(_connectionIndices[i], (ICFCItem)(object)val4);
		}
		RemoveConnections(modifiableImplementationObject, val);
		Common.RemoveAllAssociatedConnectionsOutOfRoutingTable(_host.RoutingImplementationObject, val);
		return new long[3]
		{
			((ICFCItem)_pin).Id,
			((ICFCItem)_text).Id,
			((ICFCItem)val).Id
		};
	}

	private static void RemoveConnections(ICFCImplementationObject implObj, ICFCElement element)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Expected O, but got Unknown
		if (implObj is ICFCRoutingConnection)
		{
			Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)implObj, element);
		}
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		Debug.Assert(_pin != null);
		Debug.Assert(_text != null);
		Debug.Assert(_connections != null);
		if (_bInput)
		{
			val.Inputs.Remove((ICFCItem)(object)_pin);
		}
		else
		{
			val.Outputs.Remove((ICFCItem)(object)_pin);
		}
		val.Texts.Remove((ICFCItem)(object)_text);
		foreach (ICFCConnection connection in _connections)
		{
			GetModifiableImplementationObject().Items.Remove((ICFCItem)(object)connection);
		}
		RemoveConnections(modifiableImplementationObject, val);
		Common.RemoveAllAssociatedConnectionsOutOfRoutingTable(_host.RoutingImplementationObject, val);
		return new long[3]
		{
			((ICFCItem)_pin).Id,
			((ICFCItem)_text).Id,
			((ICFCItem)val).Id
		};
	}
}
