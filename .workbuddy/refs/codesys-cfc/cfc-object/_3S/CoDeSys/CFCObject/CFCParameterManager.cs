using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class CFCParameterManager : ICFCParameterManager
{
	private LList<ICFCParameter2> _parameters;

	private ICFCImplementationObject _impl;

	private bool _bAmbigousInstanceUsage;

	public bool AmbigousInstanceUsage => _bAmbigousInstanceUsage;

	private void Collect(Predicate<ICFCItem> predicate)
	{
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00eb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f2: Expected O, but got Unknown
		//IL_01bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c6: Expected O, but got Unknown
		//IL_010a: Unknown result type (might be due to invalid IL or missing references)
		//IL_01de: Unknown result type (might be due to invalid IL or missing references)
		_bAmbigousInstanceUsage = false;
		_parameters.Clear();
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(predicate);
		_impl.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		string stInstanceText = default(string);
		foreach (ICFCElement item in collectItemsVisitor.Result)
		{
			ICFCElement val = item;
			ref string reference = ref stInstanceText;
			ICFCItem obj = val.Texts[val.Inputs.Count + val.Outputs.Count + 1];
			reference = ((ICFCText)((obj is ICFCText) ? obj : null)).Text;
			if (val.Parameters != null && val.Parameters.Count > 0)
			{
				if (!_bAmbigousInstanceUsage && !string.IsNullOrEmpty(stInstanceText) && _parameters != null && _parameters.Any((ICFCParameter2 p) => p.Instance.Equals(stInstanceText, StringComparison.InvariantCultureIgnoreCase)))
				{
					_bAmbigousInstanceUsage = true;
				}
				foreach (ICFCParameter item2 in (IEnumerable)val.Parameters)
				{
					ICFCParameter val2 = item2;
					if (!string.IsNullOrEmpty(stInstanceText) && val2 is ICFCParameter2)
					{
						((ICFCParameter2)val2).Instance = stInstanceText;
						_parameters.Add((ICFCParameter2)(object)((val2 is ICFCParameter2) ? val2 : null));
					}
				}
			}
			if (!(val is ICFCElement4) || ((ICFCElement4)val).PreparedParameters == null)
			{
				continue;
			}
			if (!_bAmbigousInstanceUsage && !string.IsNullOrEmpty(stInstanceText) && _parameters != null && _parameters.Any((ICFCParameter2 p) => p.Instance.Equals(stInstanceText, StringComparison.InvariantCultureIgnoreCase)))
			{
				_bAmbigousInstanceUsage = true;
			}
			foreach (ICFCParameter item3 in (IEnumerable)((ICFCElement4)val).PreparedParameters)
			{
				ICFCParameter val3 = item3;
				if (!string.IsNullOrEmpty(stInstanceText) && val3 is ICFCParameter2)
				{
					((ICFCParameter2)val3).Instance = stInstanceText;
					_parameters.Add((ICFCParameter2)(object)((val3 is ICFCParameter2) ? val3 : null));
				}
			}
		}
	}

	public CFCParameterManager(ICFCImplementationObject impl)
	{
		if (impl == null)
		{
			throw new ArgumentNullException("implementationobject");
		}
		_impl = impl;
		_parameters = new LList<ICFCParameter2>();
	}

	public IEnumerable<ICFCParameter2> GetAllParameters(ParameterOrigin origin)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		Collect(delegate(ICFCItem item)
		{
			//IL_001d: Unknown result type (might be due to invalid IL or missing references)
			ICFCElement val = (ICFCElement)(object)((item is ICFCElement) ? item : null);
			if (val != null && val.Parameters != null)
			{
				return true;
			}
			return (val is ICFCElement4 && ((ICFCElement4)item).PreparedParameters != null) ? true : false;
		});
		return _parameters.Where((ICFCParameter2 p) => p.Origin == origin);
	}

	public IEnumerable<ICFCParameter2> GetAllParameters(ParameterOrigin origin, ICFCElement owningElement)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		Collect(delegate(ICFCItem item)
		{
			ICFCElement val = (ICFCElement)(object)((item is ICFCElement) ? item : null);
			return (val != null && ((ICFCItem)val).Id == ((ICFCItem)owningElement).Id) ? true : false;
		});
		return _parameters.Where((ICFCParameter2 p) => p.Origin == origin);
	}
}
