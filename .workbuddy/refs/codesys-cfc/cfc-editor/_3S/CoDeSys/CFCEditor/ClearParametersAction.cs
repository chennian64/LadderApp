#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ClearParametersAction : AbstractAction
{
	private long _nItemId;

	private ICFCParameter[] _parameters;

	private ICFCParameter[] _preparedParameters;

	private bool _bParameters;

	private bool _bPreparedParameters;

	public override string Description => string.Empty;

	public ClearParametersAction(IHost host, long elementId, bool bParameters, bool bPreparedParameters)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("element");
		}
		_bParameters = bParameters;
		_bPreparedParameters = bPreparedParameters;
		_nItemId = ((ICFCItem)val).Id;
		if (_bParameters)
		{
			_parameters = (ICFCParameter[])(object)new ICFCParameter[val.Parameters.Count];
			val.Parameters.CopyTo((Array)_parameters, 0);
		}
		if (_bPreparedParameters && val is ICFCElement4 && ((ICFCElement4)((val is ICFCElement4) ? val : null)).PreparedParameters != null)
		{
			_preparedParameters = (ICFCParameter[])(object)new ICFCParameter[((ICFCElement4)((val is ICFCElement4) ? val : null)).PreparedParameters.Count];
			((ICFCElement4)((val is ICFCElement4) ? val : null)).PreparedParameters.CopyTo((Array)_preparedParameters, 0);
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		if (_bParameters)
		{
			ICFCParameter[] parameters = _parameters;
			for (int i = 0; i < parameters.Length; i++)
			{
				ICFCParameter val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCParameter>(parameters[i], modifiableImplementationObject, bAlwaysAssignNewIds: false);
				val.Parameters.Add((ICFCItem)(object)val2);
			}
		}
		if (_bPreparedParameters && val is ICFCElement4 && _preparedParameters != null)
		{
			ICFCParameter[] parameters = _preparedParameters;
			for (int i = 0; i < parameters.Length; i++)
			{
				ICFCParameter val3 = AbstractAction.CreateCloneOfPrototypeItem<ICFCParameter>(parameters[i], modifiableImplementationObject, bAlwaysAssignNewIds: false);
				((ICFCElement4)((val is ICFCElement4) ? val : null)).PreparedParameters.Add((ICFCItem)(object)val3);
			}
		}
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		if (_bParameters)
		{
			val.Parameters.Clear();
		}
		if (_bPreparedParameters && val is ICFCElement4 && ((ICFCElement4)val).PreparedParameters != null)
		{
			((ICFCElement4)val).PreparedParameters.Clear();
		}
		return new long[1] { _nItemId };
	}
}
