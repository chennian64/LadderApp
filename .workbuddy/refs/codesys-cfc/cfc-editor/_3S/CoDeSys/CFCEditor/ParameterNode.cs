using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class ParameterNode : IParameterTreeNode, ITreeTableNode
{
	private ParameterModel _model;

	private ICFCParameter2 _parameter;

	private ICFCWatchBox _watchBox;

	private int _nIndex;

	private string _stNewValue;

	private ITreeTableNode _parent;

	internal const int COLUMNINDEX_PARAMETER = 0;

	internal const int COLUMNINDEX_TYPE = 1;

	internal const int COLUMNINDEX_VALUE = 2;

	internal const int COLUMNINDEX_INITIALVALUE = 3;

	internal const int COLUMNINDEX_MIN = 4;

	internal const int COLUMNINDEX_MAX = 5;

	internal const int COLUMNINDEX_UNIT = 6;

	internal const int COLUMNINDEX_DESCRIPTION = 7;

	private static readonly Image s_image = Bitmap.FromHicon(((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(SectionNode), "_3S.CoDeSys.CFCEditor.Resources.ParameterSmall.ico").Handle);

	public bool HasChildren => false;

	public int ChildCount => 0;

	internal string PreparedString
	{
		get
		{
			ICFCParameterPresenter presenter = _model.Presenter;
			if (presenter != null && presenter.PreparedParameters != null)
			{
				foreach (KeyValuePair<long, object> preparedParameter in presenter.PreparedParameters)
				{
					if (preparedParameter.Key == ((ICFCItem)Parameter).Id)
					{
						return $"[{preparedParameter.Value.ToString()}]";
					}
				}
				return string.Empty;
			}
			return string.Empty;
		}
	}

	private string ValueString => _stNewValue;

	public ITreeTableNode Parent
	{
		get
		{
			return _parent;
		}
		set
		{
			_parent = value;
		}
	}

	public ICFCParameter2 Parameter => _parameter;

	public string NewValue => _stNewValue;

	public ICFCWatchBox WatchBox => _watchBox;

	public IList<IParameterTreeNode> ChildNodes => null;

	public ParameterNode(ParameterModel model, ICFCParameter2 parameter, int nIndex, ICFCWatchBox watchBox = null, ITreeTableNode parent = null)
	{
		if (model == null)
		{
			throw new ArgumentNullException("model");
		}
		if (parameter == null)
		{
			throw new ArgumentNullException("parameter");
		}
		_model = model;
		_parameter = parameter;
		_watchBox = watchBox;
		_nIndex = nIndex;
		_stNewValue = ((((ICFCParameter)_parameter).Value != null) ? ((ICFCParameter)_parameter).Value : string.Empty);
		_parent = parent;
	}

	public object GetValue(int nColumnIndex)
	{
		switch (nColumnIndex)
		{
		case 0:
			return new IconLabelTreeTableViewCellData(s_image, (((ICFCParameter)_parameter).Identifier != null) ? ((ICFCParameter)_parameter).Identifier : string.Empty);
		case 1:
			if (((ICFCParameter)_parameter).Type == null)
			{
				return string.Empty;
			}
			return ((object)((ICFCParameter)_parameter).Type).ToString();
		case 2:
			return ValueString;
		case 3:
			if (((ICFCParameter)_parameter).InitialValue == null)
			{
				return string.Empty;
			}
			return ((ICFCParameter)_parameter).InitialValue;
		case 7:
			if (_parameter.Description == null)
			{
				return string.Empty;
			}
			return _parameter.Description;
		case 6:
			if (_parameter.Unit == null)
			{
				return string.Empty;
			}
			return _parameter.Unit;
		case 4:
			if (_parameter.Min == null)
			{
				return string.Empty;
			}
			return _parameter.Min;
		case 5:
			if (_parameter.Max == null)
			{
				return string.Empty;
			}
			return _parameter.Max;
		default:
			throw new ArgumentOutOfRangeException("nColumnIndex");
		}
	}

	public void SetValue(int nColumnIndex, object value)
	{
		//IL_0300: Unknown result type (might be due to invalid IL or missing references)
		//IL_0307: Invalid comparison between Unknown and I4
		//IL_0314: Unknown result type (might be due to invalid IL or missing references)
		//IL_031b: Invalid comparison between Unknown and I4
		//IL_039e: Unknown result type (might be due to invalid IL or missing references)
		//IL_03a5: Invalid comparison between Unknown and I4
		//IL_0428: Unknown result type (might be due to invalid IL or missing references)
		//IL_042f: Invalid comparison between Unknown and I4
		//IL_04b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_04b9: Invalid comparison between Unknown and I4
		if (value == null)
		{
			throw new ArgumentNullException("value");
		}
		if (nColumnIndex == 2)
		{
			if (!string.IsNullOrEmpty(value.ToString()) && !string.IsNullOrEmpty(_parameter.Min) && !string.IsNullOrEmpty(_parameter.Max))
			{
				string text = ((object)((ICFCParameter)_parameter).Type).ToString();
				IConverterFromIEC converterFromIEC = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterFromIEC();
				string text2 = value.ToString();
				object value2 = default(object);
				TypeClass val = default(TypeClass);
				switch (text)
				{
				case "REAL":
				case "LREAL":
				{
					CultureInfo provider = new CultureInfo("en-US");
					if (double.TryParse(text2, NumberStyles.Float | NumberStyles.AllowThousands, provider, out var dValue) & double.TryParse(_parameter.Min, NumberStyles.Float | NumberStyles.AllowThousands, provider, out var dMin) & double.TryParse(_parameter.Max, NumberStyles.Float | NumberStyles.AllowThousands, provider, out var dMax))
					{
						CheckRange(() => dValue >= dMin && dValue <= dMax, text2, _parameter.Min, _parameter.Max);
					}
					break;
				}
				case "UINT":
				case "USINT":
				case "UDINT":
				case "ULINT":
				case "WORD":
				case "DWORD":
				case "LWORD":
				case "BYTE":
				{
					converterFromIEC.GetInteger(text2, ref value2, ref val);
					ulong ui64Value = Convert.ToUInt64(value2);
					converterFromIEC.GetInteger(_parameter.Min, ref value2, ref val);
					ulong ui64Min = Convert.ToUInt64(value2);
					converterFromIEC.GetInteger(_parameter.Max, ref value2, ref val);
					ulong ui64Max = Convert.ToUInt64(value2);
					CheckRange(() => ui64Value >= ui64Min && ui64Value <= ui64Max, text2, _parameter.Min, _parameter.Max);
					break;
				}
				case "INT":
				case "SINT":
				case "DINT":
				case "LINT":
				{
					converterFromIEC.GetInteger(text2, ref value2, ref val);
					long i64Value = Convert.ToInt64(value2);
					converterFromIEC.GetInteger(_parameter.Min, ref value2, ref val);
					long i64Min = Convert.ToInt64(value2);
					converterFromIEC.GetInteger(_parameter.Max, ref value2, ref val);
					long i64Max = Convert.ToInt64(value2);
					CheckRange(() => i64Value >= i64Min && i64Value <= i64Max, text2, _parameter.Min, _parameter.Max);
					break;
				}
				default:
					if ((int)((ICFCParameter)_parameter).Type.Class == 18 || (int)((ICFCParameter)_parameter).Type.Class == 37)
					{
						long lValue = converterFromIEC.GetDuration(text2);
						long lMin = converterFromIEC.GetDuration(_parameter.Min);
						long lMax = converterFromIEC.GetDuration(_parameter.Max);
						CheckRange(() => lValue >= lMin && lValue <= lMax, text2, _parameter.Min, _parameter.Max);
					}
					else if ((int)((ICFCParameter)_parameter).Type.Class == 19)
					{
						DateTime dtMin = converterFromIEC.GetDate(_parameter.Min);
						DateTime dtMax = converterFromIEC.GetDate(_parameter.Max);
						DateTime dtValue = converterFromIEC.GetDate(text2);
						CheckRange(() => dtValue >= dtMin && dtValue <= dtMax, text2, _parameter.Min, _parameter.Max);
					}
					else if ((int)((ICFCParameter)_parameter).Type.Class == 20)
					{
						DateTime dtMin2 = converterFromIEC.GetDateAndTime(_parameter.Min);
						DateTime dtMax2 = converterFromIEC.GetDateAndTime(_parameter.Max);
						DateTime dtValue2 = converterFromIEC.GetDateAndTime(text2);
						CheckRange(() => dtValue2 >= dtMin2 && dtValue2 <= dtMax2, text2, _parameter.Min, _parameter.Max);
					}
					else if ((int)((ICFCParameter)_parameter).Type.Class == 21)
					{
						DateTime dtMin3 = converterFromIEC.GetTimeOfDay(_parameter.Min);
						DateTime dtMax3 = converterFromIEC.GetTimeOfDay(_parameter.Max);
						DateTime dtValue3 = converterFromIEC.GetTimeOfDay(text2);
						CheckRange(() => dtValue3 >= dtMin3 && dtValue3 <= dtMax3, text2, _parameter.Min, _parameter.Max);
					}
					break;
				}
			}
			else
			{
				_stNewValue = value.ToString();
			}
			_model.RaiseChanged(new TreeTableModelEventArgs(null, _nIndex, this));
			return;
		}
		throw new InvalidOperationException("This cell is read-only.");
	}

	private void CheckRange(Func<bool> funcPositive, string stValue, string stMin, string stMax)
	{
		if (funcPositive())
		{
			_stNewValue = stValue;
			return;
		}
		throw new FormatException(string.Format(Strings.ValueNotInRange, stValue, stMin, stMax));
	}

	public int GetIndex(ITreeTableNode node)
	{
		return -1;
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		return null;
	}

	public bool IsEditable(int nColumnIndex)
	{
		return nColumnIndex == 2;
	}

	public int CompareTo(IParameterTreeNode otherNode, int sortColumn)
	{
		if (otherNode == null)
		{
			throw new ArgumentNullException("otherNode");
		}
		if (sortColumn == 0)
		{
			string strA = (GetValue(sortColumn) as IconLabelTreeTableViewCellData).Label.ToString();
			if (otherNode is SectionNode)
			{
				return string.Compare(strA, (otherNode as SectionNode).Name, ignoreCase: true);
			}
			if (otherNode is ParameterNode)
			{
				return string.Compare(strA, ((otherNode as ParameterNode).GetValue(sortColumn) as IconLabelTreeTableViewCellData).Label.ToString(), ignoreCase: true);
			}
			return 0;
		}
		if (otherNode is ParameterNode)
		{
			return string.Compare(GetValue(sortColumn).ToString(), (otherNode as ParameterNode).GetValue(sortColumn).ToString(), ignoreCase: true);
		}
		return 0;
	}
}
