#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUImage;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BoxTreeSymbolInfoSetter : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private ISignature _isign;

	private IPreCompileContext _precom;

	private IPrecompileScope5 _prescope;

	private static string[] stDelimiters;

	private string _stGuessType;

	private bool _bAttributeChanged;

	private bool _bTypeChanged;

	private bool _bSizeChanged;

	private bool _bOutCommented;

	private int _nProjectHandle;

	private Guid _objGuid;

	private NWLDisplayMode _dm;

	private bool _bIsExcludedFromBuild;

	private INWLTypeProvider _typeProvider;

	private LDictionary<long, BoxPinGroups> _pinGroupsOfObject;

	private IAdapter _adapter;

	public LDictionary<long, BoxPinGroups> PinGroupsOfObject => _pinGroupsOfObject;

	public bool OutCommented
	{
		get
		{
			return _bOutCommented;
		}
		set
		{
			_bOutCommented = value;
		}
	}

	public bool AttributeChange => _bAttributeChanged;

	public bool LayoutChangeRequired => _bSizeChanged;

	private event EventHandler<BoxPinGroupEventArgs> _ehBoxPinGroupStateToggled;

	public BoxTreeSymbolInfoSetter(int nProjectHandle, Guid objGuid, IAdapter adapter, ISignature isign, IPreCompileContext precom, NWLDisplayMode dm, bool bIsExcludedFromBuild, LDictionary<long, BoxPinGroups> pinGroupsOfObject)
	{
		//IL_007d: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		if (stDelimiters == null)
		{
			stDelimiters = new string[1];
			stDelimiters[0] = "\r\n";
		}
		_isign = isign;
		_precom = precom;
		if (_precom != null && isign != null)
		{
			ref IPrecompileScope5 prescope = ref _prescope;
			IPrecompileScope obj = precom.CreatePrecompileScope(isign.ObjectGuid);
			prescope = (IPrecompileScope5)(object)((obj is IPrecompileScope5) ? obj : null);
		}
		_bAttributeChanged = false;
		_bTypeChanged = false;
		_bSizeChanged = false;
		_nProjectHandle = nProjectHandle;
		_objGuid = objGuid;
		_dm = dm;
		_bIsExcludedFromBuild = bIsExcludedFromBuild;
		_typeProvider = APEnvironment.CreateTypeProvider();
		if (isign != null)
		{
			_typeProvider.Initialize(nProjectHandle, isign.ObjectGuid);
		}
		_pinGroupsOfObject = pinGroupsOfObject;
		_adapter = adapter;
	}

	public void TogglePinGroupState(EventHandler<BoxPinGroupEventArgs> ehBoxPinGroupStateToggled)
	{
		this._ehBoxPinGroupStateToggled = ehBoxPinGroupStateToggled;
	}

	public void SetOperandInfo(IOperand iop)
	{
		//IL_028a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0290: Invalid comparison between Unknown and I4
		//IL_017a: Unknown result type (might be due to invalid IL or missing references)
		if (iop == null)
		{
			return;
		}
		IOperand5 val = (IOperand5)(object)((iop is IOperand5) ? iop : null);
		string text = ((val != null) ? val.TheSymbolComment : iop.SymbolComment);
		string text2 = ((val != null) ? val.TheAddress : iop.Address);
		if (iop.OperandExpr != null)
		{
			iop.OperandExpr = iop.OperandExpr.Trim();
		}
		if (val != null)
		{
			val.TheSymbolComment = "";
			val.TheAddress = "";
		}
		else
		{
			iop.SymbolComment = "";
			iop.Address = "";
		}
		if (iop.OperandExpr == "SAFEBOOL#TRUE" || iop.OperandExpr == "SAFEBOOL#FALSE")
		{
			iop.Type = SafetyTypes.stSAFEBOOL;
		}
		else if (iop.OperandExpr == "???" && _stGuessType != null)
		{
			iop.Type = _stGuessType;
		}
		else if (_typeProvider != null)
		{
			bool flag = false;
			IIdentifierInfo[] operandDeclarationInfo = _typeProvider.GetOperandDeclarationInfo(iop);
			if (operandDeclarationInfo != null && operandDeclarationInfo.Length >= 1 && operandDeclarationInfo[0] != null && operandDeclarationInfo[0].Type != null)
			{
				string text3 = ((object)operandDeclarationInfo[0].Type).ToString();
				text = operandDeclarationInfo[0].Comment;
				text2 = ((operandDeclarationInfo[0].Variable == null || operandDeclarationInfo[0].Variable.Address == null) ? "" : ((object)operandDeclarationInfo[0].Variable.Address).ToString());
				if (iop.Type != text3 && (int)_dm == 0 && ((iop.Type == "BOOL" && text3 != "BOOL") || (iop.Type != "BOOL" && text3 == "BOOL")))
				{
					flag = true;
				}
				iop.Type = text3;
				_bTypeChanged = true;
				if (val != null)
				{
					val.TheSymbolComment = text;
					val.TheAddress = text2;
				}
				else
				{
					iop.SymbolComment = text;
					iop.Address = text2;
				}
				_bAttributeChanged |= ((val != null) ? val.TheAddress : iop.Address) != text2 || ((val != null) ? val.TheSymbolComment : iop.SymbolComment) != text || _bTypeChanged;
				_bSizeChanged |= ((val != null) ? val.TheAddress : iop.Address).Length > text2.Length || ((val != null) ? val.TheSymbolComment : iop.SymbolComment).Length > text.Length || flag;
				return;
			}
			if ((int)_dm == 1)
			{
				iop.Type = null;
			}
			if (iop is IOperand2 && ((IOperand2)((iop is IOperand2) ? iop : null)).Boolean)
			{
				_stGuessType = "BOOL";
			}
			if (operandDeclarationInfo != null && operandDeclarationInfo.Length != 0 && operandDeclarationInfo[0].Type == null && _stGuessType != null)
			{
				iop.Type = _stGuessType;
				return;
			}
		}
		_bAttributeChanged |= ((val != null) ? val.TheAddress : iop.Address) != text2 || ((val != null) ? val.TheSymbolComment : iop.SymbolComment) != text;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		SetOperandInfo(ibto.Operand);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_0516: Unknown result type (might be due to invalid IL or missing references)
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_0157: Invalid comparison between Unknown and I4
		//IL_015a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0161: Invalid comparison between Unknown and I4
		//IL_05b0: Unknown result type (might be due to invalid IL or missing references)
		IBoxTree[] inputItemList = ibtb.InputItemList;
		IOperand[] list = ibtb.Outputs.List;
		ISignature2 val = null;
		if (ibtb.Instance != null)
		{
			_ = ibtb.Instance.OperandExpr != null;
		}
		else
			_ = 0;
		Common.GetEnByPropertyOrParam(ibtb);
		PrimaryPinGroup primaryPinGroup = null;
		BoxPinGroups boxPinGroups = null;
		if (_pinGroupsOfObject == null)
		{
			_pinGroupsOfObject = new LDictionary<long, BoxPinGroups>();
		}
		_pinGroupsOfObject.Remove(((INWLItem)ibtb).Id);
		primaryPinGroup = Common.CreateMainPinGroup(ibtb);
		boxPinGroups = new BoxPinGroups(primaryPinGroup);
		if (_precom != null)
		{
			val = GetBoxSignature(ibtb.BoxType);
			if (val != null)
			{
				IVariable[] allVariables = (IVariable[])(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables(val, ((ICompileContextCommon)_precom).ApplicationGuid);
				LList<string> lList = new LList<string>(PinGroupStateOption.GetAllPinGroupsOfBox(_objGuid, ((INWLItem)ibtb).Id));
				foreach (IVariable ivar in allVariables)
				{
					if ((!ibtb.InputParams.Names.Contains(ivar.OrgName) && !ibtb.OutputParams.Names.Contains(ivar.OrgName)) || !ivar.HasAttribute("pingroup"))
					{
						continue;
					}
					int result = 1;
					bool flag = false;
					if (_adapter != null && _adapter.IsIBoxTreeBox8(ibtb) && ((int)((ISignature)val).POUType == 87 || (int)((ISignature)val).POUType == 118) && ivar.HasFlag((VarFlag)1073741824))
					{
						flag = true;
						if ((!ivar.HasAttribute(Common.ST_MINIMAL_NUMBER) || !int.TryParse(ivar.GetAttributeValue(Common.ST_MINIMAL_NUMBER), out result)) && ivar.HasAttribute(Common.ST_DEFAULT_NUMBER))
						{
							int.TryParse(ivar.GetAttributeValue(Common.ST_DEFAULT_NUMBER), out result);
						}
						int num = ibtb.InputParams.Names.Count((string p) => p.Equals(ivar.OrgName, StringComparison.InvariantCultureIgnoreCase));
						if (num != result)
						{
							result = num;
						}
					}
					for (int j = 0; j < result; j++)
					{
						string attributeValue = ivar.GetAttributeValue("pingroup");
						bool flag2 = ivar.GetFlag((VarFlag)2) || ivar.GetFlag((VarFlag)8);
						bool flag3 = ivar.GetFlag((VarFlag)4);
						lList.Remove(attributeValue);
						if (!string.IsNullOrWhiteSpace(attributeValue) && (flag2 || flag3))
						{
							NamedPinGroup namedPinGroup = boxPinGroups.GetPinGroup(attributeValue);
							if (namedPinGroup == null)
							{
								namedPinGroup = new NamedPinGroup(attributeValue, ((INWLItem)ibtb).Id);
								boxPinGroups.AddPinGroup(namedPinGroup);
								if (namedPinGroup != null)
								{
									bool expanded = PinGroupStateOption.GetExpanded(_objGuid, ((INWLItem)ibtb).Id, attributeValue);
									((ICollapsiblePinGroup)namedPinGroup).SetState((!expanded) ? GroupState.Collapsed : GroupState.Expanded);
								}
								namedPinGroup.StateToggled += this._ehBoxPinGroupStateToggled;
							}
							string orgName = ivar.OrgName;
							AbstractPin pin = primaryPinGroup.GetPin(orgName);
							if (pin != null)
							{
								primaryPinGroup.Move(pin, namedPinGroup, !flag);
							}
							else
							{
								pin = ((!flag2) ? ((AbstractPin)new OutputPin(orgName)) : ((AbstractPin)new InputPin(orgName)));
								namedPinGroup.AddPin(pin);
							}
						}
						if (ivar.GetFlag((VarFlag)2) || ivar.GetFlag((VarFlag)8))
						{
							string text = Common.GetVariableType(ivar);
							if (ivar.GetFlag((VarFlag)8))
							{
								text += "[REF]";
							}
							ibtb.InputParams.SetType(ivar.OrgName, text);
							AbstractPin abstractPin = boxPinGroups.FindPinByName(ivar.OrgName);
							if (abstractPin != null)
							{
								abstractPin.Type = text;
							}
						}
					}
				}
				foreach (string item in lList)
				{
					PinGroupStateOption.RemovePinGroupOfBox(_objGuid, ((INWLItem)ibtb).Id, item);
				}
				for (int k = 0; k < allVariables.Length; k++)
				{
					if (allVariables[k].GetFlag((VarFlag)4))
					{
						IVariable val2 = allVariables[k];
						ibtb.OutputParams.SetType(val2.OrgName, ((object)val2.Type).ToString());
						AbstractPin abstractPin2 = boxPinGroups.FindPinByName(val2.OrgName);
						if (abstractPin2 != null)
						{
							abstractPin2.Type = ((object)val2.Type).ToString();
						}
					}
				}
			}
			if (Options.Singleton.ShowBoxIcon)
			{
				GetBoxImage(ibtb, (ISignature)(object)val);
			}
		}
		_pinGroupsOfObject.Add(((INWLItem)ibtb).Id, boxPinGroups);
		string[] types;
		if (val != null)
		{
			types = ibtb.OutputParams.Types;
			for (int l = 0; l < list.Length; l++)
			{
				if (types.Length > l)
				{
					_stGuessType = types[l];
				}
				else
				{
					_stGuessType = null;
				}
				SetOperandInfo(list[l]);
				_stGuessType = null;
			}
		}
		else
		{
			for (int m = 0; m < list.Length; m++)
			{
				SetOperandInfo(list[m]);
			}
		}
		for (int n = 0; n < list.Length; n++)
		{
			if (list[n] is IOperand2)
			{
				((IOperand2)list[n]).IsLValue = true;
			}
		}
		if (ibtb.Instance.OperandExpr != null)
		{
			_stGuessType = ibtb.BoxType;
			SetOperandInfo(ibtb.Instance);
		}
		_stGuessType = null;
		types = ibtb.InputParams.Types;
		for (int num2 = 0; num2 < inputItemList.Length; num2++)
		{
			if (types.Length > num2)
			{
				_stGuessType = types[num2];
			}
			inputItemList[num2].Visit((IBoxTreeVisitor)(object)this);
			_stGuessType = null;
		}
		bool flag4 = false;
		if (_typeProvider != null)
		{
			flag4 = _typeProvider.Wired(ibtb, _dm, (TypeHandlingMode)1, true, (string[])null);
		}
		string text2 = ibtb.BoxType.ToUpperInvariant().Trim();
		if (flag4 && (text2 == "AND" || text2 == "OR"))
		{
			((IBoxTreeBox4)((ibtb is IBoxTreeBox4) ? ibtb : null)).Ordinary = false;
		}
		else
		{
			((IBoxTreeBox4)((ibtb is IBoxTreeBox4) ? ibtb : null)).Ordinary = true;
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		//IL_01a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ba: Unknown result type (might be due to invalid IL or missing references)
		IOperand[] list = ibta.Outputs.List;
		if (list.Length != 0 && list[0] != null)
		{
			if (list[0].OperandExpr == "???" && list[0].Type == "BOOL")
			{
				_stGuessType = "BOOL";
			}
			else
			{
				if (list[0].OperandExpr == "???" && !string.IsNullOrEmpty(list[0].Type) && list[0].Type != "BOOL")
				{
					list[0].Type = string.Empty;
				}
				if (ibta.RValue is IBoxTreeBox || (ibta.RValue is IBoxTreeOperand && !string.IsNullOrEmpty(((IBoxTreeOperand)ibta.RValue).Operand.Type)))
				{
					IBoxTree rValue = ibta.RValue;
					IBoxTreeBox val = (IBoxTreeBox)(object)((rValue is IBoxTreeBox) ? rValue : null);
					if (val != null && _precom != null)
					{
						if (GetBoxSignature(val.BoxType) != null)
						{
							int num = -1;
							for (int i = 0; i < val.Outputs.List.Length; i++)
							{
								if (val.Outputs.List[i] == null)
								{
									num = i;
									break;
								}
							}
							if (num != -1 && val.OutputParams.Types.Length > num)
							{
								_stGuessType = val.OutputParams.Types[num];
							}
						}
						else
						{
							Common.GetBoxTypes(val, Guid.Empty, out var _, out var stOutputTypes);
							if (stOutputTypes.Length != 0)
							{
								_stGuessType = stOutputTypes[stOutputTypes.Length - 1];
							}
						}
					}
					if (_stGuessType == null)
					{
						_stGuessType = "BOOL";
					}
				}
			}
		}
		for (int j = 0; j < list.Length; j++)
		{
			SetOperandInfo(list[j]);
			if (list[j] is IOperand2)
			{
				((IOperand2)list[j]).IsLValue = true;
			}
		}
		if (list.Length != 0)
		{
			_stGuessType = list[0].Type;
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		_stGuessType = null;
	}

	private ISignature2 GetBoxSignature(string stBoxType)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		if ((int)Common.GetOperator(stBoxType) != 0)
		{
			return null;
		}
		ISignature2 val = null;
		val = Common.FindSignatureByBoxName(_nProjectHandle, _isign.ObjectGuid, stBoxType, out var opCallType, out var opCallTypePOU, out var instance, bForceLoadLibraries: false, bUseAppGuid: false);
		if (val == null && (int)Common.GetOperator(stBoxType) == 0 && _bIsExcludedFromBuild)
		{
			val = Common.FindSignatureByBoxName(_nProjectHandle, _isign.ObjectGuid, stBoxType, out opCallType, out opCallTypePOU, out instance, bForceLoadLibraries: false, bUseAppGuid: true);
		}
		return val;
	}

	private void GetBoxImage(IBoxTreeBox ibtb, ISignature signature)
	{
		int num = -1;
		Guid guid = Guid.Empty;
		if (signature != null)
		{
			IProject projectByLibraryId = LibManHelper.GetProjectByLibraryId(signature.LibraryPath);
			if (projectByLibraryId != null)
			{
				num = projectByLibraryId.Handle;
			}
			guid = signature.ObjectGuid;
		}
		if (num >= 0 && guid != Guid.Empty && ((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(num, guid))
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(num, guid);
			Debug.Assert(objectToRead != null);
			IObjectProperty property = objectToRead.GetProperty(Common.GUID_POUIMAGEPROPERTY);
			IPOUImageProperty2 val = (IPOUImageProperty2)(object)((property is IPOUImageProperty2) ? property : null);
			if (val != null && ((IPOUImageProperty)val).RenderedImage != null)
			{
				if (_bOutCommented)
				{
					((IBoxTreeBox3)((ibtb is IBoxTreeBox3) ? ibtb : null)).Image = val.FadedImage;
				}
				else
				{
					((IBoxTreeBox3)((ibtb is IBoxTreeBox3) ? ibtb : null)).Image = ((IPOUImageProperty)val).RenderedImage;
				}
			}
			return;
		}
		Icon icon = null;
		switch (ibtb.BoxType.ToUpperInvariant().Trim())
		{
		case "EQ":
			icon = (_bOutCommented ? Icons.OperatorEqGrayBig : Icons.OperatorEqBig);
			break;
		case "NE":
			icon = (_bOutCommented ? Icons.OperatorNeGrayBig : Icons.OperatorNeBig);
			break;
		case "LT":
			icon = (_bOutCommented ? Icons.OperatorLtGrayBig : Icons.OperatorLtBig);
			break;
		case "GT":
			icon = (_bOutCommented ? Icons.OperatorGtGrayBig : Icons.OperatorGtBig);
			break;
		case "LE":
			icon = (_bOutCommented ? Icons.OperatorLeGrayBig : Icons.OperatorLeBig);
			break;
		case "GE":
			icon = (_bOutCommented ? Icons.OperatorGeGrayBig : Icons.OperatorGeBig);
			break;
		case "AND":
			icon = (_bOutCommented ? Icons.OperatorAndGrayBig : Icons.OperatorAndBig);
			break;
		case "OR":
			icon = (_bOutCommented ? Icons.OperatorOrGrayBig : Icons.OperatorOrBig);
			break;
		case "XOR":
			icon = (_bOutCommented ? Icons.OperatorXorGrayBig : Icons.OperatorXorBig);
			break;
		case "ADD":
			icon = (_bOutCommented ? Icons.OperatorAddGrayBig : Icons.OperatorAddBig);
			break;
		case "SUB":
			icon = (_bOutCommented ? Icons.OperatorSubGrayBig : Icons.OperatorSubBig);
			break;
		case "MUL":
			icon = (_bOutCommented ? Icons.OperatorMulGrayBig : Icons.OperatorMulBig);
			break;
		case "DIV":
			icon = (_bOutCommented ? Icons.OperatorDivGrayBig : Icons.OperatorDivBig);
			break;
		}
		if (icon != null)
		{
			Bitmap bitmap = icon.ToBitmap();
			bitmap.MakeTransparent(Color.White);
			Image image = new Bitmap(bitmap);
			((IBoxTreeBox3)((ibtb is IBoxTreeBox3) ? ibtb : null)).Image = image;
		}
		else
		{
			((IBoxTreeBox3)((ibtb is IBoxTreeBox3) ? ibtb : null)).Image = null;
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		IBoxTree[] trees = ibtp.Trees;
		for (int i = 0; i < trees.Length; i++)
		{
			trees[i].Visit((IBoxTreeVisitor)(object)this);
		}
		if (ibtp.Input != null)
		{
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}
}
