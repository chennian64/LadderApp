#define DEBUG
using System;
using System.Diagnostics;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLCalculatedOnlineValue : AbstractNWLOnlineValue
{
	private INWLOnlineValue[] _valueInputs;

	private string _stOperation;

	private bool _bFlowControlActive;

	protected OnlineValuesTable _ovTable;

	private long _lId;

	public override INWLOnlineValue WiredOr
	{
		get
		{
			return _ovWiredOr;
		}
		set
		{
			_ovWiredOr = value;
			if (!(_stOperation == "OR"))
			{
				return;
			}
			for (int i = 0; i < _valueInputs.Length; i++)
			{
				if (_valueInputs[i] != null)
				{
					_valueInputs[i].WiredOr = value;
				}
			}
		}
	}

	public override uint? Value
	{
		get
		{
			if (_lId != -1 && _ovTable.ValueExists(_lId))
			{
				return _ovTable.GetValue(_lId);
			}
			bool flag;
			if (_stOperation == "AND")
			{
				flag = true;
				for (int i = 0; i < _valueInputs.Length; i++)
				{
					uint? num = ((_valueInputs[i] != null) ? _valueInputs[i].Value : null);
					if (num.HasValue)
					{
						flag = flag && num.Value != 0;
						continue;
					}
					_ovTable.AddValue(_lId, null);
					return null;
				}
			}
			else
			{
				if (!(_stOperation == "OR"))
				{
					return null;
				}
				flag = false;
				for (int j = 0; j < _valueInputs.Length; j++)
				{
					uint? num2 = ((_valueInputs[j] != null) ? _valueInputs[j].Value : null);
					if (num2.HasValue)
					{
						flag = flag || num2.Value != 0;
						continue;
					}
					_ovTable.AddValue(_lId, null);
					return null;
				}
			}
			_ovTable.AddValue(_lId, flag ? 1u : 0u);
			return flag ? 1u : 0u;
		}
	}

	public override bool Valid
	{
		get
		{
			if (_stOperation != "AND" && _stOperation != "OR")
			{
				return false;
			}
			if (_ovTable.ValidExists(_lId))
			{
				return _ovTable.GetValid(_lId);
			}
			for (int i = 0; i < _valueInputs.Length; i++)
			{
				if (_valueInputs[i] == null || !_valueInputs[i].Valid)
				{
					_ovTable.AddValid(_lId, bValid: false);
					return false;
				}
			}
			_ovTable.AddValid(_lId, bValid: true);
			return true;
		}
	}

	public override NWLOnlineValueType Type => NWLOnlineValueType.typeBool;

	public override FlowControlState FlowState
	{
		get
		{
			FlowControlState flowControlState;
			if (!_bFlowControlActive)
			{
				flowControlState = FlowControlState.Monitored;
			}
			else
			{
				if (_ovTable.FlowStateExists(_lId))
				{
					FlowControlState? flowControlState2 = _ovTable.GetFlowControlState(_lId);
					if (flowControlState2.HasValue)
					{
						return flowControlState2.Value;
					}
				}
				flowControlState = FlowControlState.FlowReached;
				for (int i = 0; i < _valueInputs.Length; i++)
				{
					if (_valueInputs[i] != null && _valueInputs[i].Value.HasValue)
					{
						switch (_valueInputs[i].FlowState)
						{
						case FlowControlState.FlowNotReached:
							flowControlState = FlowControlState.FlowNotReached;
							break;
						case FlowControlState.Monitored:
							flowControlState = FlowControlState.Monitored;
							break;
						default:
							continue;
						}
					}
					else
					{
						flowControlState = FlowControlState.FlowNotReached;
					}
					break;
				}
				if ((_stOperation == "AND" || _stOperation == "OR") && flowControlState != FlowControlState.FlowNotReached)
				{
					_ovTable.AddFlowState(_lId, flowControlState);
				}
			}
			return flowControlState;
		}
		set
		{
			base.FlowState = value;
		}
	}

	public NWLCalculatedOnlineValue(int nInputs, string stOperation, long lId, OnlineValuesTable ovTable, bool bFlowControlModeActive)
	{
		_valueInputs = new INWLOnlineValue[nInputs];
		_stOperation = stOperation;
		_lId = lId;
		_ovTable = ovTable;
		_bFlowControlActive = bFlowControlModeActive;
	}

	public void SetInput(int i, INWLOnlineValue _input)
	{
		Debug.Assert(i < _valueInputs.Length);
		_valueInputs[i] = _input;
		if (_input is NWLLazyOnlineValue)
		{
			((NWLLazyOnlineValue)_input).LazyResolved += OnLazyResolved;
		}
	}

	private void OnLazyResolved(object sender, LazyResolvedEventArgs e)
	{
		if (sender is NWLLazyOnlineValue nWLLazyOnlineValue)
		{
			int num = Array.IndexOf(_valueInputs, nWLLazyOnlineValue);
			if (num > -1)
			{
				nWLLazyOnlineValue.LazyResolved -= OnLazyResolved;
				_valueInputs[num] = e.ResolvedOnlineValue;
			}
		}
	}

	public INWLOnlineValue GetInput(int i)
	{
		Debug.Assert(i < _valueInputs.Length);
		return _valueInputs[i];
	}
}
