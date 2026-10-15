using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCObject;

internal class CFCLanguageModelBuilder : ICFCLanguageModelBuilder6, ICFCLanguageModelBuilder5, ICFCLanguageModelBuilder4, ICFCLanguageModelBuilder3, ICFCLanguageModelBuilder2, ICFCLanguageModelBuilder
{
	private ILanguageModelBuilder5 _builder;

	private ICFCItem _currentItem;

	private IExprementPosition _currentPosition;

	private IExprementPosition CurrentPosition => _currentPosition;

	public ICFCItem CurrentItem
	{
		get
		{
			return _currentItem;
		}
		set
		{
			if (value != _currentItem)
			{
				_currentItem = value;
				_currentPosition = ((_currentItem != null) ? ((ILanguageModelBuilder)_builder).CreateExprementPosition(_currentItem.Id) : null);
			}
		}
	}

	internal CFCLanguageModelBuilder(ILanguageModelBuilder5 builder)
	{
		if (builder == null)
		{
			throw new ArgumentNullException("builder");
		}
		_builder = builder;
	}

	public ISequenceStatement ParseInterfaceSnippet(string snippet)
	{
		return ((ILanguageModelBuilder3)_builder).ParseInterfaceSnippet(snippet, true);
	}

	public ISequenceStatement2 ParseSTSnippet(string snippet)
	{
		return ((ILanguageModelBuilder3)_builder).ParseSTSnippet(snippet, true);
	}

	public IExpression GetExpressionForItem(ICFCItem item, int index)
	{
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_0072: Unknown result type (might be due to invalid IL or missing references)
		if (item == null)
		{
			return null;
		}
		if (item is ICanProvideStructuredLanguageModel)
		{
			ICFCItem currentItem = _currentItem;
			CurrentItem = item;
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0) && currentItem is ICFCConnection && item is ICFCElement && index + ((ICFCElement)item).Inputs.Count <= ((ICFCElement)item).Texts.Count - 1)
			{
				CurrentItem = ((ICFCElement)item).Texts[index + ((ICFCElement)item).Inputs.Count];
			}
			IExpression expression = ((ICanProvideStructuredLanguageModel)item).GetExpression((ICFCLanguageModelBuilder)(object)this, index);
			CurrentItem = currentItem;
			return expression;
		}
		string expression2 = item.GetExpression(index);
		if (expression2 == null)
		{
			return null;
		}
		return ((ILanguageModelBuilder3)_builder).ParseExpression(expression2, true);
	}

	public bool IsExpressionForItemAnImplicitVariable(ICFCItem item, int index)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		if (item == null)
		{
			return false;
		}
		if (item is ICanProvideStructuredLanguageModel)
		{
			return ((ICanProvideStructuredLanguageModel)item).IsExpressionAnImplicitVariable((ICFCLanguageModelBuilder)(object)this, index);
		}
		return item.GetExpression(index)?.Contains("__") ?? false;
	}

	public IExpression CreateExpression(string text)
	{
		if (text == null)
		{
			return null;
		}
		text = $"{{p {CurrentItem.Id}}}{text}";
		string text2 = default(string);
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)80))
		{
			return _builder.ParseExpression((IExprementPosition)null, text, true, true, ref text2);
		}
		return ((ILanguageModelBuilder3)_builder).ParseExpression(text, true);
	}

	public IExpression CreateVariableExpression(string text)
	{
		if (text == null)
		{
			return null;
		}
		return (IExpression)(object)((ILanguageModelBuilder)_builder).CreateVariableExpression(CurrentPosition, text);
	}

	public IExpression CreateCompoAccessExpression(string name, string member)
	{
		if (name == null || member == null)
		{
			return null;
		}
		IExpression val = ((ILanguageModelBuilder3)_builder).ParseExpression(name, true);
		IVariableExpression2 val2 = ((ILanguageModelBuilder)_builder).CreateVariableExpression(CurrentPosition, member.Trim());
		return (IExpression)(object)((ILanguageModelBuilder)_builder).CreateCompoAccessExpression(CurrentPosition, val, val2);
	}

	public IOperatorExpression CreateNegatedExpression(IExpression expression)
	{
		if (expression == null)
		{
			return null;
		}
		return ((ILanguageModelBuilder)_builder).CreateOperatorExpression(CurrentPosition, (Operator)133, expression);
	}

	public IAssignmentExpression CreateAssignmentExpression(IExpression lhs, IExpression rhs, bool outputAssignment)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		Operator val = (Operator)(outputAssignment ? 174 : 164);
		return ((ILanguageModelBuilder)_builder).CreateAssignmentExpression(CurrentPosition, lhs, rhs, val);
	}

	public IStatement CreateErrorStatement(string pattern, params object[] args)
	{
		string text = string.Format(pattern, args);
		text = text.Replace("'", "$'");
		string text2 = $"error '{text}'";
		return ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, text2);
	}

	public IStatement CreateAssignmentStatement(IExpression lhs, IExpression rhs, SetResetRef setResetRef, bool noBp)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected I4, but got Unknown
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		IExpression val = (IExpression)(object)((ILanguageModelBuilder)_builder).CreateAssignmentExpression(CurrentPosition, lhs, rhs, (Operator)((int)setResetRef switch
		{
			1 => 165, 
			2 => 166, 
			3 => 185, 
			_ => 164, 
		}));
		IStatement val2 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateExpressionStatement(val);
		if (noBp)
		{
			IStatement val3 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "nobp");
			IStatement val4 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "bp");
			ISequenceStatement2 obj = ((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
			((ISequenceStatement)obj).AddStatement(val3);
			((ISequenceStatement)obj).AddStatement(val2);
			((ISequenceStatement)obj).AddStatement(val4);
			return (IStatement)(object)obj;
		}
		return val2;
	}

	public IJumpStatement CreateJumpStatement(string label)
	{
		if (label != null)
		{
			label = label.Trim();
		}
		return ((ILanguageModelBuilder)_builder).CreateJumpStatement(CurrentPosition, (IExpression)null, label);
	}

	public ILabelStatement CreateLabelStatement(string label)
	{
		if (label != null)
		{
			label = label.Trim();
		}
		return ((ILanguageModelBuilder)_builder).CreateLabelStatement(CurrentPosition, label);
	}

	public IReturnStatement CreateReturnStatement()
	{
		return ((ILanguageModelBuilder)_builder).CreateReturnStatement(CurrentPosition, (IExpression)null);
	}

	public IIfStatement CreateIfStatement(IExpression condition, IStatement thenBlock)
	{
		ISequenceStatement2 val = ((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
		IStatement val2 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "cfc_conditional_statement");
		((ISequenceStatement)val).AddStatement(val2);
		IStatement val3 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "nobp");
		((ISequenceStatement)val).AddStatement(val3);
		((ISequenceStatement)val).AddStatement(thenBlock);
		IStatement val4 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "bp");
		((ISequenceStatement)val).AddStatement(val4);
		return ((ILanguageModelBuilder)_builder).CreateIfStatement(CurrentPosition, condition, val);
	}

	public IVariableDeclarationListStatement CreateImplicitVariableDeclarations(IEnumerable<string> variableNames, string type, string action)
	{
		ISequenceStatement val = (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
		ICompiledType val2;
		if (type != null)
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType(type, false);
			if (val2 == null)
			{
				val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
			}
		}
		else
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
		}
		string text = null;
		if (action != null)
		{
			text = $"attribute 'action':='{action}'";
		}
		foreach (string variableName in variableNames)
		{
			if (text != null)
			{
				IStatement val3 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, text);
				val.AddStatement(val3);
			}
			IStatement val4 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "attribute 'hide'");
			val.AddStatement(val4);
			IStatement val5 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateVariableDeclarationStatement(CurrentPosition, variableName, val2, (IExpression)null, (IDirectVariable)null);
			val.AddStatement(val5);
		}
		return ((ILanguageModelBuilder)_builder).CreateVariableDeclarationListStatement(CurrentPosition, (VarFlag)1, val);
	}

	public ISequenceStatement CreateSequenceStatement()
	{
		return (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
	}

	public IStatement CreateCallStatement(IExpression target, bool negate, string callee, List<IAssignmentExpression> inputAssignments, List<IOutputAssignmentExpression> outputAssignments)
	{
		return CreateCallStatement(target, negate, callee, inputAssignments, outputAssignments, bPrefix: false);
	}

	public IStatement CreateTypeAssertionStatement(string instance, string name, bool qualifiedActionName)
	{
		string text;
		if (qualifiedActionName)
		{
			int num = name.LastIndexOf('.');
			text = ((num < 0) ? name : name.Substring(0, num));
		}
		else
		{
			text = name;
		}
		string text2 = string.Format(Strings.NotAnInstanceOf, instance, text);
		text2 = text2.Replace("$'", "'");
		IExpression val = ((ILanguageModelBuilder3)_builder).ParseExpression(instance, true);
		ICompiledType val2 = ((ILanguageModelBuilder3)_builder).ParseType(text, false);
		if (val2 != null)
		{
			IVariableReference val3 = ((ILanguageModelBuilder)_builder).CreateVariableReference(CurrentPosition, val);
			IHasTypeExpression val4 = ((ILanguageModelBuilder)_builder).CreateHasTypeExpression(CurrentPosition, val3, val2);
			return (IStatement)(object)((ILanguageModelBuilder)_builder).CreatePragmaAssertion(CurrentPosition, (IExpression)(object)val4, text2);
		}
		return (IStatement)(object)((ILanguageModelBuilder)_builder).CreateEmptyStatement(CurrentPosition);
	}

	public IStatement CreateNotIsEnumTypeAssertionStatement(string name, string error)
	{
		ICompiledType val = ((ILanguageModelBuilder3)_builder).ParseType(name, false);
		if (val != null)
		{
			IIsEnumTypeExpression val2 = ((ILanguageModelBuilder)_builder).CreateIsEnumTypeExpression(CurrentPosition, val);
			IExpression val3 = (IExpression)(object)((ILanguageModelBuilder)_builder).CreatePragmaOperatorExpression(CurrentPosition, (Operator)133, (IExpression)(object)val2, (IExpression)null);
			return (IStatement)(object)((ILanguageModelBuilder)_builder).CreatePragmaAssertion(CurrentPosition, val3, error);
		}
		return (IStatement)(object)((ILanguageModelBuilder)_builder).CreateEmptyStatement(CurrentPosition);
	}

	public IOutputAssignmentExpression CreateOutputAssignmentExpression(IAssignmentExpression assignmentExpression, bool negate)
	{
		return (IOutputAssignmentExpression)(object)new OutputAssignmentExpression(assignmentExpression, negate);
	}

	public bool IsValidTypeSpecification(string name)
	{
		if (name != null)
		{
			return ((ILanguageModelBuilder3)_builder).ParseType(name, false) != null;
		}
		return false;
	}

	public IStatement CreateWarningStatement(string pattern, params object[] args)
	{
		string text = string.Format(pattern, args);
		text = text.Replace("'", "$'");
		string text2 = $"warning '{text}'";
		return ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, text2);
	}

	public IExpression CreateVariableExpression(ICFCText name)
	{
		if (name == null)
		{
			return null;
		}
		ICFCItem currentItem = _currentItem;
		CurrentItem = (ICFCItem)(object)name;
		IVariableExpression2 result = ((ILanguageModelBuilder)_builder).CreateVariableExpression(CurrentPosition, name.Text);
		CurrentItem = currentItem;
		return (IExpression)(object)result;
	}

	public IStatement CreateParameterInitializationStatement(string stVariable, string stVariableType, string stMethod)
	{
		ISequenceStatement val = (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
		ICompiledType val2;
		if (stVariableType != null)
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType(stVariableType, false);
			if (val2 == null)
			{
				val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
			}
		}
		else
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
		}
		IStatement val3 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(CurrentPosition, "attribute 'hide'");
		val.AddStatement(val3);
		IExpression val4 = ((ILanguageModelBuilder2)_builder).ParseInitialisation($"{stMethod}()");
		IStatement val5 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateVariableDeclarationStatement(CurrentPosition, stVariable, val2, val4, (IDirectVariable)null);
		val.AddStatement(val5);
		return (IStatement)(object)((ILanguageModelBuilder)_builder).CreateVariableDeclarationListStatement(CurrentPosition, (VarFlag)1, val);
	}

	public IVariableDeclarationListStatement CreateImplicitVariableDeclarations(IDictionary<long, string> variableNames, string type, string action)
	{
		ISequenceStatement val = (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement(CurrentPosition);
		ICompiledType val2;
		if (type != null)
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType(type, false);
			if (val2 == null)
			{
				val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
			}
		}
		else
		{
			val2 = ((ILanguageModelBuilder3)_builder).ParseType("__LAZY", false);
		}
		string text = null;
		if (action != null)
		{
			text = $"attribute 'action':='{action}'";
		}
		foreach (KeyValuePair<long, string> variableName in variableNames)
		{
			IExprementPosition val3 = ((ILanguageModelBuilder)_builder).CreateExprementPosition(variableName.Key);
			if (text != null)
			{
				IStatement val4 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(val3, text);
				val.AddStatement(val4);
			}
			IStatement val5 = ((ILanguageModelBuilder3)_builder).CreatePragmaStatement2(val3, "attribute 'hide'");
			val.AddStatement(val5);
			IStatement val6 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateVariableDeclarationStatement(val3, variableName.Value, val2, (IExpression)null, (IDirectVariable)null);
			val.AddStatement(val6);
		}
		return ((ILanguageModelBuilder)_builder).CreateVariableDeclarationListStatement(CurrentPosition, (VarFlag)1, val);
	}

	public IStatement CreateNonFormalCallStatement(IExpression target, bool negate, string callee, IList<IExpression> inputarguments, IList<IOutputAssignmentExpression> outputAssignments)
	{
		if (inputarguments == null)
		{
			inputarguments = new List<IExpression>();
		}
		List<IAssignmentExpression> list = new List<IAssignmentExpression>();
		List<IExpression> list2 = new List<IExpression>();
		if (outputAssignments != null)
		{
			foreach (IOutputAssignmentExpression outputAssignment in outputAssignments)
			{
				list.Add(outputAssignment.AssignmentExpression);
				if (outputAssignment.Negate)
				{
					list2.Add(outputAssignment.AssignmentExpression.RValue);
				}
			}
		}
		IExpression val = ((ILanguageModelBuilder3)_builder).ParseExpression(callee, true);
		IExpression val2 = (IExpression)(object)((ILanguageModelBuilder3)_builder).CreateNonFormalCallExpression(CurrentPosition, val, (IExpression)null, (ICompiledType)null, (IEnumerable<IExpression>)inputarguments, (IEnumerable<IAssignmentExpression>)list);
		ISequenceStatement val3 = (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement((target != null) ? ((ILanguageModelBuilder)_builder).CreateExprementPosition(((IExprement)target).Position.Position) : CurrentPosition);
		if (target != null)
		{
			if (negate)
			{
				val2 = (IExpression)(object)((ILanguageModelBuilder)_builder).CreateOperatorExpression(CurrentPosition, (Operator)133, val2);
			}
			IStatement val4 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateAssignmentStatement(((ILanguageModelBuilder)_builder).CreateExprementPosition(((IExprement)target).Position.Position), target, val2);
			val3.AddStatement(val4);
		}
		else
		{
			IStatement val5 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateExpressionStatement(val2);
			val3.AddStatement(val5);
		}
		foreach (IExpression item in list2)
		{
			IExpression val6 = (IExpression)(object)CreateNegatedExpression(item);
			IStatement val7 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateAssignmentStatement(CurrentPosition, item, val6);
			val3.AddStatement(val7);
		}
		return (IStatement)(object)val3;
	}

	public IStatement CreateCallStatement(IExpression target, bool negate, string callee, List<IAssignmentExpression> inputAssignments, List<IOutputAssignmentExpression> outputAssignments, bool bPrefix, List<IAssignmentExpression> inoutAssignments = null)
	{
		if (inputAssignments == null)
		{
			inputAssignments = new List<IAssignmentExpression>();
		}
		List<IAssignmentExpression> list = new List<IAssignmentExpression>();
		List<IExpression> list2 = new List<IExpression>();
		if (outputAssignments != null)
		{
			foreach (IOutputAssignmentExpression outputAssignment in outputAssignments)
			{
				list.Add(outputAssignment.AssignmentExpression);
				if (outputAssignment.Negate)
				{
					list2.Add(outputAssignment.AssignmentExpression.RValue);
				}
			}
		}
		IExpression val = ((ILanguageModelBuilder3)_builder).ParseExpression(callee, true);
		ISequenceStatement val2 = (ISequenceStatement)(object)((ILanguageModelBuilder)_builder).CreateSequenceStatement((target != null) ? ((ILanguageModelBuilder)_builder).CreateExprementPosition(((IExprement)target).Position.Position) : CurrentPosition);
		if (bPrefix && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0))
		{
			foreach (IAssignmentExpression inputAssignment in inputAssignments)
			{
				IExpression lhs = CreateExpression(((IExprement)val).ToString() + "." + ((IExprement)inputAssignment.LValue).ToString());
				IStatement val3 = CreateAssignmentStatement(lhs, inputAssignment.RValue, (SetResetRef)0, noBp: true);
				val2.AddStatement(val3);
			}
			inputAssignments.Clear();
			if (inoutAssignments != null)
			{
				inputAssignments.AddRange(inoutAssignments);
			}
		}
		IExpression val4 = (IExpression)(object)((ILanguageModelBuilder)_builder).CreateCallExpression(CurrentPosition, val, (IExpression)null, (ICompiledType)null, inputAssignments, list);
		if (target != null)
		{
			if (negate)
			{
				val4 = (IExpression)(object)((ILanguageModelBuilder)_builder).CreateOperatorExpression(CurrentPosition, (Operator)133, val4);
			}
			IStatement val5 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateAssignmentStatement(((ILanguageModelBuilder)_builder).CreateExprementPosition(((IExprement)target).Position.Position), target, val4);
			val2.AddStatement(val5);
		}
		else
		{
			IStatement val6 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateExpressionStatement(val4);
			val2.AddStatement(val6);
		}
		foreach (IExpression item in list2)
		{
			IExpression val7 = (IExpression)(object)CreateNegatedExpression(item);
			IStatement val8 = (IStatement)(object)((ILanguageModelBuilder)_builder).CreateAssignmentStatement(CurrentPosition, item, val7);
			val2.AddStatement(val8);
		}
		return (IStatement)(object)val2;
	}
}
