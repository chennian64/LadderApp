using System;
using System.Collections.Generic;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ForceValueAction : AbstractAction
{
	private long _nElementId;

	private long _nPinId;

	private string _stStatement;

	private bool _bRemovePreparation;

	private GfxEdAdapter _adapter;

	private IBP4 _existingBP;

	private IBP4 _createdBP;

	private Guid _appGuid;

	public override string Description => string.Empty;

	public ForceValueAction(IHost host, GfxEdAdapter adapter, long nElementId, long nPinId, string stStatement, bool bRemove)
		: base(host)
	{
		if (string.IsNullOrEmpty(stStatement))
		{
			throw new ArgumentNullException("stStatement");
		}
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_nElementId = nElementId;
		_nPinId = nPinId;
		_stStatement = stStatement;
		_bRemovePreparation = bRemove;
		_adapter = adapter;
		_appGuid = Common.GetApplicationGuid(_host.ProjectHandle, _host.ObjectGuid);
		IBPManager7 bPMgrOrNull = APEnvironment.BPMgrOrNull;
		IBP[] array = ((bPMgrOrNull != null) ? bPMgrOrNull.GetBreakpoints(_appGuid, _host.ProjectHandle, _host.ObjectGuid) : null) ?? null;
		if (array == null)
		{
			return;
		}
		IBP[] array2 = array;
		foreach (IBP val in array2)
		{
			PositionHelper.SplitPosition(val.Position, out var nPositionId, out var _);
			if (nPositionId == _nElementId)
			{
				_existingBP = (IBP4)(object)((val is IBP4) ? val : null);
				break;
			}
		}
	}

	public override object Undo()
	{
		return -1;
	}

	public override object Redo()
	{
		if (APEnvironment.BPMgrOrNull != null)
		{
			_host.ImplementationObject.Find(_nPinId);
			if (!_bRemovePreparation)
			{
				if (_existingBP == null)
				{
					_createdBP = (IBP4)(object)APEnvironment.BPMgrOrNull.CreateBreakpoint(_appGuid, _host.ProjectHandle, _host.ObjectGuid, _nElementId, (IEnumerable<string>)new string[0], (string[])null, (HitCountCondition)0, 0, true, string.Empty, _stStatement, string.Empty);
					SetBreakpoint((IBP)(object)_createdBP);
				}
				else
				{
					string text = _stStatement.Substring(0, _stStatement.IndexOf(":=") - 1);
					if (!string.IsNullOrEmpty(_existingBP.CodeToExecute) && _existingBP.CodeToExecute.Contains(text))
					{
						_existingBP.CodeToExecute = RemoveStatementFromCode(text, _existingBP.CodeToExecute);
					}
					if (!string.IsNullOrEmpty(_existingBP.CodeToExecute))
					{
						string codeToExecute = _existingBP.CodeToExecute + Environment.NewLine + _stStatement;
						_existingBP.CodeToExecute = codeToExecute;
					}
					else
					{
						_existingBP.CodeToExecute = _stStatement;
					}
					SetBreakpoint((IBP)(object)_existingBP);
					_adapter.AdaptOnlineMode();
				}
			}
			else if (_existingBP != null && _existingBP.CodeToExecute.Contains(_stStatement))
			{
				_existingBP.CodeToExecute = RemoveStatementFromCode(_stStatement, _existingBP.CodeToExecute);
				if (string.IsNullOrEmpty(_existingBP.CodeToExecute))
				{
					((IBPManager)APEnvironment.BPMgrOrNull).ClearBreakpoint((IBP)(object)_existingBP);
				}
				else
				{
					SetBreakpoint((IBP)(object)_existingBP);
					_adapter.AdaptOnlineMode();
				}
			}
			return _nPinId;
		}
		return -1;
	}

	private void SetBreakpoint(IBP breakpoint)
	{
		if (((IBPManager)APEnvironment.BPMgrOrNull).SetBreakpoint(breakpoint))
		{
			((IBPManager)APEnvironment.BPMgrOrNull).DisableBreakpoint(breakpoint);
			((IBPManager)APEnvironment.BPMgrOrNull).EnableBreakpoint(breakpoint);
		}
	}

	private string RemoveStatementFromCode(string stStatement, string stCode)
	{
		int num = stCode.IndexOf(stStatement);
		int num2 = stCode.IndexOf(';', num);
		return stCode.Remove(num, num2 - num + 1).TrimEnd();
	}
}
