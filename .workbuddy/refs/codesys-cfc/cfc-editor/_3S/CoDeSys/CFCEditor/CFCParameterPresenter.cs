#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{7330521E-1259-4244-88C1-8A153730A689}")]
public class CFCParameterPresenter : ICFCParameterPresenter, IDisposable
{
	private ICFCParameterView _view;

	private ICFCElement4 _element;

	private GfxEdAdapter _gfxEdAdapter;

	private LDictionary<ICFCParameter2, ICFCWatchBox> _parameterToWatchBox = new LDictionary<ICFCParameter2, ICFCWatchBox>();

	private LDictionary<IOnlineVarRef, ICFCParameter2> _onlineVarRefToParameter = new LDictionary<IOnlineVarRef, ICFCParameter2>();

	private string _stInstance;

	private bool _bLoggedOut;

	private bool _bViewClosed;

	internal long ElementId => ((ICFCItem)_element).Id;

	internal bool ViewClosed => _bViewClosed;

	public Guid ObjectGuid => _gfxEdAdapter.Host.ObjectGuid;

	public int ProjectHandle => _gfxEdAdapter.Host.ProjectHandle;

	private bool Offline
	{
		get
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			if (!(_gfxEdAdapter.Host.OnlineState.OnlineApplication == Guid.Empty))
			{
				return _bLoggedOut;
			}
			return true;
		}
	}

	public IDictionary<long, object> PreparedParameters
	{
		get
		{
			IDictionary<long, object> dictionary = null;
			IEnumerable<long> enumerable = null;
			enumerable = ((!Offline) ? CFCPreparedParameterHandler.Instance.GetParameters(ElementId) : (from p in _gfxEdAdapter.Host.ParameterImplementationObject.ParameterManager.GetAllParameters((ParameterOrigin)1, (ICFCElement)(object)_element)
				select ((ICFCItem)p).Id));
			foreach (long preparedParameterId in enumerable)
			{
				object obj = null;
				ICFCParameter val = null;
				if (((ICFCElement)_element).Parameters != null)
				{
					val = ((IEnumerable)((ICFCElement)_element).Parameters).OfType<ICFCParameter>().FirstOrDefault((ICFCParameter p) => ((ICFCItem)p).Id == preparedParameterId);
				}
				if (val == null && _element.PreparedParameters != null)
				{
					ICFCParameter tmp = ((IEnumerable)_element.PreparedParameters).OfType<ICFCParameter>().FirstOrDefault((ICFCParameter p) => ((ICFCItem)p).Id == preparedParameterId);
					if (tmp != null)
					{
						if (((ICFCElement)_element).Parameters != null)
						{
							val = ((IEnumerable)((ICFCElement)_element).Parameters).OfType<ICFCParameter>().FirstOrDefault((ICFCParameter p) => p.Identifier == tmp.Identifier);
						}
						if (Offline && val != null)
						{
							obj = tmp.Value;
						}
					}
				}
				if (val != null)
				{
					if (obj == null)
					{
						obj = CFCPreparedParameterHandler.Instance.GetValue(preparedParameterId);
					}
					if (dictionary == null)
					{
						dictionary = new LDictionary<long, object>();
					}
					dictionary[((ICFCItem)val).Id] = obj;
				}
			}
			return dictionary;
		}
	}

	public bool CanSavePreparedParameters
	{
		get
		{
			if (_gfxEdAdapter.Host is CFCEditor && ((CFCEditor)_gfxEdAdapter.Host).CanIncurPreparedParameters)
			{
				return true;
			}
			return false;
		}
	}

	public CFCParameterPresenter()
	{
	}

	internal CFCParameterPresenter(ICFCParameterView view, ICFCElement element, GfxEdAdapter gfxEdAdapter)
	{
		if (view == null)
		{
			throw new ArgumentNullException("view");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		if (gfxEdAdapter == null)
		{
			throw new ArgumentNullException("gfxedadapter");
		}
		if (!(element is ICFCElement4))
		{
			throw new Exception("ICFCElement4 required");
		}
		_view = view;
		_element = (ICFCElement4)(object)((element is ICFCElement4) ? element : null);
		_gfxEdAdapter = gfxEdAdapter;
		ref string stInstance = ref _stInstance;
		ICFCItem obj = ((ICFCElement)_element).Texts[((ICFCElement)_element).Inputs.Count + ((ICFCElement)_element).Outputs.Count + 1];
		stInstance = ((ICFCText)((obj is ICFCText) ? obj : null)).Text;
	}

	private void OnOnlineStateChanged(object sender, EventArgs e)
	{
		InitializeView();
	}

	public void InitializeView()
	{
		//IL_0076: Unknown result type (might be due to invalid IL or missing references)
		//IL_007c: Invalid comparison between Unknown and I4
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d2: Invalid comparison between Unknown and I4
		//IL_0119: Unknown result type (might be due to invalid IL or missing references)
		//IL_0123: Expected O, but got Unknown
		if (_element == null)
		{
			throw new Exception("element has not been initialized, yet.");
		}
		_element = Common.GetElementFromObject(_gfxEdAdapter.Host, ElementId);
		_parameterToWatchBox.Clear();
		DetachFromEvents();
		if (((ICFCElement)_element).Parameters != null)
		{
			LList<ICFCParameter2> lList = new LList<ICFCParameter2>(((IEnumerable)((ICFCElement)_element).Parameters).OfType<ICFCParameter2>());
			for (int i = 0; i < lList.Count; i++)
			{
				ICFCParameter2 val = lList[i];
				if ((int)val.Origin == 1)
				{
					continue;
				}
				WatchBox watchBox = null;
				if (!string.IsNullOrEmpty(_gfxEdAdapter.Host.OnlineState.InstancePath) && !_bLoggedOut)
				{
					string text = $"{_stInstance}.{((ICFCParameter)val).Identifier}";
					if ((int)((ICFCParameter)val).Type.Class == 22)
					{
						text += "^";
					}
					watchBox = _gfxEdAdapter.InlineMonitoring.GetParameterWatchBox((ICFCItem)(object)val, text);
					if (watchBox != null && watchBox.OnlineVarRef != null)
					{
						watchBox.OnlineVarRef.ResumeMonitoring();
						watchBox.OnlineVarRef.Changed += new OnlineVarRefEventHandler(OnOnlineVarRefChanged);
						_onlineVarRefToParameter[watchBox.OnlineVarRef] = val;
						UpdateParameterHandler(val, watchBox.OnlineVarRef);
					}
				}
				_parameterToWatchBox[val] = (ICFCWatchBox)(object)watchBox;
			}
			_view.SetParameters((IDictionary<ICFCParameter2, ICFCWatchBox>)_parameterToWatchBox);
		}
		AttachToEvents();
		_bViewClosed = false;
	}

	private void UpdateParameterHandler(ICFCParameter2 parameter, IOnlineVarRef onlineVarRef)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		if (parameter == null || (int)onlineVarRef.State != 0)
		{
			return;
		}
		object obj = ((onlineVarRef.Value == null) ? string.Empty : onlineVarRef.Value);
		if (obj == null)
		{
			return;
		}
		string iECValue = GetIECValue((ICFCParameter)(object)parameter, obj);
		if (string.IsNullOrEmpty(((ICFCParameter)parameter).Value))
		{
			if (((ICFCParameter)parameter).InitialValue == null || !((ICFCParameter)parameter).InitialValue.Equals(iECValue, StringComparison.InvariantCultureIgnoreCase) || CFCPreparedParameterHandler.Instance.ParameterValues.Any((KeyValuePair<long, object> p) => p.Key == ((ICFCItem)parameter).Id))
			{
				CFCPreparedParameterHandler.Instance.AddParameterValue(((ICFCItem)parameter).Id, iECValue, ElementId);
			}
		}
		else if (!((ICFCParameter)parameter).Value.Equals(iECValue, StringComparison.InvariantCultureIgnoreCase))
		{
			CFCPreparedParameterHandler.Instance.AddParameterValue(((ICFCItem)parameter).Id, iECValue, ElementId);
		}
		else
		{
			CFCPreparedParameterHandler.Instance.RemoveParameterValue(((ICFCItem)parameter).Id);
		}
	}

	private string GetIECValue(ICFCParameter parameter, object onlineValue)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Expected I4, but got Unknown
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Invalid comparison between Unknown and I4
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Invalid comparison between Unknown and I4
		//IL_00ea: Unknown result type (might be due to invalid IL or missing references)
		IConverterToIEC converterToIEC = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)1);
		string result = string.Empty;
		if (onlineValue == null)
		{
			return result;
		}
		try
		{
			TypeClass @class = parameter.Type.Class;
			switch (@class - 18)
			{
			default:
			{
				if ((int)@class != 28)
				{
					if ((int)@class != 37)
					{
						result = converterToIEC.GetLiteralText(onlineValue, parameter.Type.Class);
						break;
					}
					goto case 0;
				}
				result = ((!UseQualifiedAccess(parameter.Type, out var stNamespace)) ? onlineValue.ToString() : $"{stNamespace}.{onlineValue}");
				break;
			}
			case 0:
			{
				if (long.TryParse(onlineValue.ToString(), out var result3))
				{
					result = converterToIEC.GetDuration(result3);
				}
				break;
			}
			case 3:
			{
				if (DateTime.TryParse(onlineValue.ToString(), out var result5))
				{
					result = converterToIEC.GetTimeOfDay(result5);
				}
				break;
			}
			case 1:
			{
				if (DateTime.TryParse(onlineValue.ToString(), out var result4))
				{
					result = converterToIEC.GetDate(result4);
				}
				break;
			}
			case 2:
			{
				if (DateTime.TryParse(onlineValue.ToString(), out var result2))
				{
					result = converterToIEC.GetDateAndTime(result2);
				}
				break;
			}
			}
		}
		catch (Exception)
		{
			result = onlineValue.ToString();
		}
		return result;
	}

	private bool UseQualifiedAccess(IType type, out string stNamespace)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		stNamespace = string.Empty;
		IType obj = ((type is IUserdefType2) ? type : null);
		if (((obj != null) ? ((IUserdefType2)obj).NameExpression : null) is ICompoAccessExpression)
		{
			string[] array = ((IExprement)((IUserdefType2)type).NameExpression).ToString().Split('.');
			if (array.Length == 2)
			{
				stNamespace = array[0];
				return true;
			}
		}
		return false;
	}

	private void OnViewClosing(object sender, EventArgs e)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Expected O, but got Unknown
		DetachFromEvents();
		if (!string.IsNullOrEmpty(_gfxEdAdapter.Host.OnlineState.InstancePath))
		{
			try
			{
				foreach (ICFCWatchBox value in _parameterToWatchBox.Values)
				{
					if (value != null)
					{
						value.OnlineVarRef.SuspendMonitoring();
						value.OnlineVarRef.Changed -= new OnlineVarRefEventHandler(OnOnlineVarRefChanged);
					}
				}
			}
			catch
			{
			}
		}
		SaveParameters();
		_bViewClosed = true;
	}

	private void SaveParameters()
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		if (!string.IsNullOrEmpty(_gfxEdAdapter.Host.OnlineState.InstancePath))
		{
			return;
		}
		try
		{
			IDictionary<long, string> changedParameters = _view.ChangedParameters;
			Debug.Assert(changedParameters != null);
			if (!changedParameters.Any() || !_gfxEdAdapter.Host.AttemptToModify())
			{
				return;
			}
			try
			{
				_gfxEdAdapter.Host.BeginCompoundAction();
				foreach (long key in changedParameters.Keys)
				{
					ICFCItem obj = _gfxEdAdapter.Host.ImplementationObject.Find(key);
					ICFCParameter val = (ICFCParameter)(object)((obj is ICFCParameter) ? obj : null);
					string text = changedParameters[key];
					Debug.Assert(val != null);
					Debug.Assert(text != null);
					_gfxEdAdapter.Host.PerformAction((IUndoableAction)(object)new ChangeParameterAction(_gfxEdAdapter.Host, val, text), recordForUndo: true, restoreOldSelection: false);
				}
			}
			finally
			{
				_gfxEdAdapter.Host.EndCompoundAction();
			}
		}
		catch
		{
		}
	}

	private void AttachToEvents()
	{
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Expected O, but got Unknown
		_view.ViewClosing += OnViewClosing;
		if (_gfxEdAdapter != null && _gfxEdAdapter.Host is CFCEditor)
		{
			((CFCEditor)_gfxEdAdapter.Host).OnlineStateChanged += OnOnlineStateChanged;
		}
		APEnvironment.OnlineMgr.BeforeApplicationLogin += new BeforeApplicationLoginEventHandler(OnOnlineMgrBeforeApplicationLogin);
	}

	private void OnOnlineMgrBeforeApplicationLogin(object sender, OnlineCancelEventArgs e)
	{
		if (e.ObjectGuid == Common.GetApplicationGuid(_gfxEdAdapter.Host.ProjectHandle, _gfxEdAdapter.Host.ObjectGuid))
		{
			SaveParameters();
		}
	}

	private void DetachFromEvents()
	{
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Expected O, but got Unknown
		_view.ViewClosing -= OnViewClosing;
		if (_gfxEdAdapter != null && _gfxEdAdapter.Host is CFCEditor)
		{
			((CFCEditor)_gfxEdAdapter.Host).OnlineStateChanged -= OnOnlineStateChanged;
		}
		APEnvironment.OnlineMgr.BeforeApplicationLogin -= new BeforeApplicationLoginEventHandler(OnOnlineMgrBeforeApplicationLogin);
	}

	private void OnOnlineVarRefChanged(IOnlineVarRef onlineVarRef)
	{
		try
		{
			if (onlineVarRef == null || !_onlineVarRefToParameter.TryGetValue(onlineVarRef, out var parameter))
			{
				return;
			}
			try
			{
				if (onlineVarRef.PreparedValue == null)
				{
					string iECValue = GetIECValue((ICFCParameter)(object)parameter, onlineVarRef.Value);
					ICFCParameter2 val = ((_element.PreparedParameters != null) ? ((IEnumerable)_element.PreparedParameters).OfType<ICFCParameter2>().FirstOrDefault((ICFCParameter2 p) => ((ICFCParameter)p).Identifier.Equals(((ICFCParameter)parameter).Identifier, StringComparison.InvariantCultureIgnoreCase) && (int)p.Origin == 1) : null);
					if (val != null && !CFCPreparedParameterHandler.Instance.ClearedParameterElementIds.Contains(((ICFCItem)_element).Id))
					{
						CFCPreparedParameterHandler.Instance.AddParameterValue(((ICFCItem)val).Id, iECValue, ElementId);
					}
					else
					{
						UpdateParameterHandler(parameter, onlineVarRef);
					}
				}
			}
			catch
			{
			}
		}
		finally
		{
			_view.Refresh();
		}
	}

	public IEnumerable<ICFCParameter2> GetParameters(ParameterOrigin orgin)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		if ((int)orgin == 0)
		{
			foreach (ICFCParameter item in (IEnumerable)((ICFCElement)_element).Parameters)
			{
				ICFCParameter val = item;
				yield return (ICFCParameter2)(object)((val is ICFCParameter2) ? val : null);
			}
		}
		else
		{
			if ((int)orgin != 1 || _element == null || _element.PreparedParameters == null)
			{
				yield break;
			}
			foreach (ICFCParameter item2 in (IEnumerable)_element.PreparedParameters)
			{
				ICFCParameter val2 = item2;
				yield return (ICFCParameter2)(object)((val2 is ICFCParameter2) ? val2 : null);
			}
		}
	}

	public void ClearPreparedParameters()
	{
		if (_parameterToWatchBox.Values.Any((ICFCWatchBox p) => p != null))
		{
			foreach (long item in (IEnumerable<long>)new LList<long>(CFCPreparedParameterHandler.Instance.GetParameters(ElementId)))
			{
				CFCPreparedParameterHandler.Instance.ClearParameter(item);
			}
		}
		else
		{
			_gfxEdAdapter.Host.PerformAction((IUndoableAction)(object)new ClearParametersAction(_gfxEdAdapter.Host, ElementId, bParameters: false, bPreparedParameters: true), recordForUndo: true, restoreOldSelection: false);
		}
		_view.Refresh();
	}

	public void SavePreparedParameters()
	{
		if (_gfxEdAdapter.Host is CFCEditor && ((CFCEditor)_gfxEdAdapter.Host).CanIncurPreparedParameters && _gfxEdAdapter.Host.AttemptToModify())
		{
			((CFCEditor)_gfxEdAdapter.Host).IncurPreparedParameters();
			_gfxEdAdapter.HandleInstanceTextChanged(ElementId);
			ref ICFCElement4 element = ref _element;
			ICFCItem obj = ((ICFCImplementationObject)_gfxEdAdapter.Host.ParameterImplementationObject).Find(ElementId);
			element = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
			InitializeView();
		}
	}

	public void Dispose()
	{
		if (_view != null)
		{
			DetachFromEvents();
			_view.Close();
			((IDisposable)_view).Dispose();
			_view = null;
		}
	}
}
