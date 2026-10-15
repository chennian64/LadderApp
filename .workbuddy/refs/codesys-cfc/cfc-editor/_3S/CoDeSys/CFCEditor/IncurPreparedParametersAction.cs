#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class IncurPreparedParametersAction : AbstractAction
{
	private IList<ICFCParameter> _preparedParameters;

	private LDictionary<int, Tuple<long, string>> _indexToValue;

	public override string Description => string.Empty;

	public IncurPreparedParametersAction(IHost host, IList<ICFCParameter> preparedParameters)
		: base(host)
	{
		_preparedParameters = preparedParameters;
		_indexToValue = new LDictionary<int, Tuple<long, string>>();
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCParameterImplementationObject val = (ICFCParameterImplementationObject)(object)((modifiableImplementationObject is ICFCParameterImplementationObject) ? modifiableImplementationObject : null);
		Debug.Assert(val != null);
		for (int i = 0; i < _preparedParameters.Count; i++)
		{
			ICFCParameter preparedParameter = _preparedParameters[i];
			ICFCParameter val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCParameter>(preparedParameter, (ICFCImplementationObject)(object)val, bAlwaysAssignNewIds: false);
			if (!_indexToValue.TryGetValue(i, out var value))
			{
				continue;
			}
			ICFCItem obj = ((ICFCImplementationObject)val).Find(value.Item1);
			ICFCElement4 val3 = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
			if (val3 == null || val3.PreparedParameters == null)
			{
				continue;
			}
			CFCPreparedParameterHandler.Instance.PreparedValuesPending = true;
			val3.PreparedParameters.Add((ICFCItem)(object)val2);
			if (value != null)
			{
				((ICFCParameter)((IEnumerable)((ICFCElement)val3).Parameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => (int)p.Origin == 0 && ((ICFCParameter)p).Identifier.Equals(preparedParameter.Identifier, StringComparison.InvariantCultureIgnoreCase))).Value = value.Item2;
			}
		}
		return null;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCParameterImplementationObject val = (ICFCParameterImplementationObject)(object)((modifiableImplementationObject is ICFCParameterImplementationObject) ? modifiableImplementationObject : null);
		Debug.Assert(val != null);
		for (int i = 0; i < _preparedParameters.Count; i++)
		{
			ICFCParameter preparedParameter = _preparedParameters[i];
			ICFCItem owner = Common.GetOwner((ICFCItem)(object)preparedParameter);
			ICFCElement val2 = (ICFCElement)(object)((owner is ICFCElement) ? owner : null);
			ICFCElement4 val3 = null;
			if (val2 != null)
			{
				ICFCItem obj = ((ICFCImplementationObject)val).Find(((ICFCItem)val2).Id);
				val3 = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
			}
			if (val3 == null && _indexToValue.TryGetValue(i, out var value))
			{
				ICFCItem obj2 = ((ICFCImplementationObject)val).Find(value.Item1);
				val3 = (ICFCElement4)(object)((obj2 is ICFCElement4) ? obj2 : null);
			}
			if (val3 != null)
			{
				Debug.Assert(val3.PreparedParameters != null);
				ICFCParameter val4 = (ICFCParameter)(object)((IEnumerable)((ICFCElement)val3).Parameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => (int)p.Origin == 0 && ((ICFCParameter)p).Identifier.Equals(preparedParameter.Identifier, StringComparison.InvariantCultureIgnoreCase));
				if (val4 != null)
				{
					int num = val3.PreparedParameters.IndexOf((ICFCItem)(object)preparedParameter);
					_indexToValue[i] = new Tuple<long, string>(((ICFCItem)val3).Id, val4.Value);
					val4.Value = preparedParameter.Value;
					val3.PreparedParameters.RemoveAt(num);
				}
				else
				{
					_indexToValue[i] = null;
				}
			}
		}
		CFCPreparedParameterHandler.Instance.PreparedValuesPending = false;
		return null;
	}
}
