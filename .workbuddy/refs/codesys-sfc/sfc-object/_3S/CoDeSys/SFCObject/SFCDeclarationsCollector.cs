using System;
using System.Collections;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCDeclarationsCollector : ISFCElementVisitor
{
	private LStringBuilder _sbSteps = new LStringBuilder();

	private LStringBuilder _sbTransitions = new LStringBuilder();

	private LStringBuilder _sbActions = new LStringBuilder();

	private LDictionaryCI<ISFCActionAssociation> _actions = new LDictionaryCI<ISFCActionAssociation>();

	private LDictionaryCI<IList> _branches = new LDictionaryCI<IList>();

	private ISFCImplementationObject _impl;

	private string _stNamespace;

	private SFCProperty _property;

	public static readonly string TRANSITION_TMPVAR_POSTFIX = "__";

	public string FlagDeclarations
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("{implicit on}\r\nVAR\r\n");
			AddFlagVariable(lStringBuilder, (Flags)9);
			AddFlagVariable(lStringBuilder, (Flags)0);
			AddFlagVariable(lStringBuilder, (Flags)5);
			AddFlagVariable(lStringBuilder, (Flags)8);
			AddFlagVariable(lStringBuilder, (Flags)7);
			AddFlagVariable(lStringBuilder, (Flags)1);
			AddFlagVariable(lStringBuilder, (Flags)4);
			AddFlagVariable(lStringBuilder, (Flags)3);
			AddFlagVariable(lStringBuilder, (Flags)2);
			AddFlagVariable(lStringBuilder, (Flags)10);
			AddFlagVariable(lStringBuilder, (Flags)11);
			AddFlagVariable(lStringBuilder, (Flags)6);
			if (Common.UseAnalyzationFeature)
			{
				AddFlagVariable(lStringBuilder, (Flags)13);
				AddFlagVariable(lStringBuilder, (Flags)14);
				ISFCPropertyFlagData flagData = _property.GetFlagData((Flags)13);
				if (flagData.Use)
				{
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0) && flagData.Declare)
					{
						lStringBuilder.Append("\t{attribute 'ignore-duplicate'}\r\n");
					}
					lStringBuilder.Append("\t__AnalyzeExpression : AnalyzeExpression;\r\n");
				}
				flagData = _property.GetFlagData((Flags)14);
				if (flagData.Use)
				{
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0) && flagData.Declare)
					{
						lStringBuilder.Append("\t{attribute 'ignore-duplicate'}\r\n");
					}
					lStringBuilder.Append("\t__AnalyzeExpressionTable : AnalyzeExpressionTable;\r\n");
				}
			}
			lStringBuilder.Append("END_VAR\r\n{implicit off}\r\n");
			return lStringBuilder.ToString();
		}
	}

	public string Declarations
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append(FlagDeclarations);
			lStringBuilder.Append("{implicit on}\r\nVAR\r\n");
			if (FlagUsed((Flags)10))
			{
				lStringBuilder.Append("{attribute 'ignore-duplicate'}\r\n");
				lStringBuilder.Append("__SFCTipSave: BOOL\r\n;");
				lStringBuilder.Append("{attribute 'ignore-duplicate'}\r\n");
				lStringBuilder.Append("__SFCTipEdge: BOOL\r\n;");
			}
			lStringBuilder.Append(_sbActions);
			lStringBuilder.Append(_sbSteps);
			lStringBuilder.Append(_sbTransitions);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0))
			{
				lStringBuilder.Append("\t{attribute 'hide'}\r\n");
				lStringBuilder.Append("\t{attribute 'ignore-duplicate'}\r\n");
				lStringBuilder.Append("\t__InitLocalActions: BOOL;\r\n");
			}
			lStringBuilder.Append("END_VAR\r\n{implicit off}\r\n");
			return lStringBuilder.ToString();
		}
	}

	public LDictionaryCI<IList> BranchLabels => _branches;

	private bool CalcActiveTransOnly => _property.CalcActiveTransOnly;

	public SFCDeclarationsCollector(ISFCImplementationObject impl, string stNamespace, SFCProperty property)
	{
		_stNamespace = stNamespace;
		_impl = impl;
		_property = property;
	}

	private void AddDeclaration(ISFCElement element, bool bInit, bool bIgnore, bool bTmp, LStringBuilder sb)
	{
		string variableType = element.GetVariableType(_stNamespace);
		if (element.VariableName == null || variableType == null)
		{
			return;
		}
		string text = element.VariableName;
		if (text == null)
		{
			return;
		}
		if (bTmp)
		{
			text += TRANSITION_TMPVAR_POSTFIX;
		}
		sb.Append("\t{attribute 'hide'}\r\n");
		if (bIgnore)
		{
			sb.Append("\t{attribute 'ignore-duplicate'}\r\n");
		}
		if (!bTmp)
		{
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)10))
			{
				sb.Append("\t{attribute 'sfc-variable'}\r\n");
			}
			ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
			foreach (ISFCAttribute val in attributes)
			{
				ISFCAttributeDescription attributeDescription = _impl.GetAttributeDescription(val.AttributeId);
				if (string.Compare(val.Value.Value, val.Value.Default, StringComparison.OrdinalIgnoreCase) != 0)
				{
					sb.AppendFormat("\t{{attribute {0} := {1}}}\r\n", Common.BuildIECString(attributeDescription.Identifier), Common.BuildIECString(val.Value.SymbolicValue));
				}
			}
		}
		if (bInit)
		{
			sb.AppendFormat("\t{0} : {1} := (_x := TRUE);\r\n", text, variableType);
		}
		else
		{
			sb.AppendFormat("\t{0} : {1};\r\n", text, variableType);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		if (sfcbranch.Parallel)
		{
			string identifier = Common.GetIdentifier(((ISFCElement)sfcbranch).Name);
			if (!string.IsNullOrEmpty(identifier) && !_branches.ContainsKey(identifier))
			{
				SFCBranchLabelCollector sFCBranchLabelCollector = new SFCBranchLabelCollector();
				((ISFCElement)sfcbranch).Accept((ISFCElementVisitor)(object)sFCBranchLabelCollector);
				_branches.Add(((ISFCElement)sfcbranch).Name.Value.Value, sFCBranchLabelCollector.Labels);
			}
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		AddDeclaration((ISFCElement)(object)sfctrans, bInit: false, bIgnore: false, bTmp: false, _sbTransitions);
		if (CalcActiveTransOnly)
		{
			AddDeclaration((ISFCElement)(object)sfctrans, bInit: false, bIgnore: false, bTmp: true, _sbTransitions);
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		AddDeclaration((ISFCElement)(object)sfcstep, sfcstep.InitStep, bIgnore: true, bTmp: false, _sbSteps);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		if (!_actions.ContainsKey(((ISFCElement)sfcaa).Name.Value.Value))
		{
			_actions[((ISFCElement)sfcaa).Name.Value.Value] = sfcaa;
			AddDeclaration((ISFCElement)(object)sfcaa, bInit: false, bIgnore: true, bTmp: false, _sbActions);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}

	private void AddFlagVariable(LStringBuilder sb, Flags flag)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		ISFCPropertyFlagData flagData = _property.GetFlagData(flag);
		if (flagData.Use && flagData.Declare)
		{
			sb.Append("\t{attribute 'ignore-duplicate'}\r\n");
			sb.AppendFormat("\t{0} : {1};\r\n", FlagDefinition.FLAGS_VARIABLE[flag], FlagDefinition.FLAGS_VARIABLE_TYPE[flag]);
		}
	}

	private bool FlagUsed(Flags flag)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		return _property.GetFlagData(flag).Use;
	}
}
