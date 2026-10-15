#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{A4751422-6E5B-4ae2-A4E0-8FFF1ADC15A8}")]
[StorageVersion("3.3.0.0")]
public class CFCComposerElement : AbstractCFCElement
{
	private ICFCItemList _inputs;

	private ICFCItemList _outputs;

	private ICFCItemList _texts;

	public override int MinInputPinCount => 0;

	public override int MaxInputPinCount => int.MaxValue;

	public override int MinOutputPinCount => 1;

	public override int MaxOutputPinCount => 1;

	public override bool HasEnEno => false;

	public override bool EnEno
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public override KindOfCall KindOfCall
	{
		get
		{
			return (KindOfCall)0;
		}
		set
		{
		}
	}

	public override ICFCItemList Inputs => _inputs;

	public override ICFCItemList Outputs => _outputs;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => null;

	public override ICFCItemList Items => null;

	public override string Declarations
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("VAR\r\n");
			lStringBuilder.Append("\t{implicit on}\r\n");
			lStringBuilder.AppendFormat("\t{{attribute 'hide'}} {0}: {1};\r\n", GetImplicitVariable(bDecl: true), Name);
			lStringBuilder.Append("\t{implicit off}\r\n");
			lStringBuilder.Append("END_VAR");
			return lStringBuilder.ToString();
		}
	}

	public override string Statements
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append(base.PositionPragma);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)3, (ushort)1, (ushort)0))
			{
				lStringBuilder.Append(string.Format(arg1: (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0) || !APEnvironment.Engine.OEMCustomization.HasValue("CFCObject", "StringComposerNotSupportedForEnums")) ? Strings.ComposerNotSupportedForEnums : APEnvironment.Engine.OEMCustomization.GetStringValue("CFCObject", "StringComposerNotSupportedForEnums"), format: "{{assert(NOT isenumtype({0}), '{1}')}}", arg0: Name));
			}
			if (Output.Negated)
			{
				string cannotNegateTheOutputOfAComposer = Strings.CannotNegateTheOutputOfAComposer;
				lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(cannotNegateTheOutputOfAComposer));
			}
			for (int i = 0; i < Inputs.Count; i++)
			{
				ICFCConnection inputConnection = GetInputConnection(i);
				string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
				if (text != null)
				{
					if (GetInput(i).Negated)
					{
						lStringBuilder.AppendFormat("{0}.{1} := NOT({2}); ", GetImplicitVariable(bDecl: false), GetInputText(i), text);
					}
					else
					{
						lStringBuilder.AppendFormat("{0}.{1} := {2}; ", GetImplicitVariable(bDecl: false), GetInputText(i), text);
					}
				}
			}
			return lStringBuilder.ToString();
		}
	}

	public override string StatementsNoErrors
	{
		get
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			for (int i = 0; i < Inputs.Count; i++)
			{
				ICFCConnection inputConnection = GetInputConnection(i);
				string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
				if (text != null)
				{
					if (GetInput(i).Negated)
					{
						lStringBuilder.AppendFormat("{0}.{1} := NOT({2}); ", GetImplicitVariable(bDecl: false), GetInputText(i), text);
					}
					else
					{
						lStringBuilder.AppendFormat("{0}.{1} := {2}; ", GetImplicitVariable(bDecl: false), GetInputText(i), text);
					}
				}
			}
			return lStringBuilder.ToString();
		}
	}

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => true;

	public override IInputAssistantCategory[] InputAssistantCategories => GetInputAssistantCategories();

	[DefaultSerialization("Output")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCPin Output
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCPin)_outputs[0];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_outputs.Count == 0)
			{
				_outputs.Add((ICFCItem)(object)value);
			}
			else
			{
				_outputs[0] = (ICFCItem)(object)value;
			}
		}
	}

	[DefaultSerialization("Inputs")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheInputs
	{
		get
		{
			return _inputs;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Owner != null)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_inputs != null)
			{
				_inputs.Owner = null;
			}
			_inputs = value;
			_inputs.Owner = this;
		}
	}

	[DefaultSerialization("Texts")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheTexts
	{
		get
		{
			return _texts;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Owner != null)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_texts != null)
			{
				_texts.Owner = null;
			}
			_texts = value;
			_texts.Owner = this;
		}
	}

	private string Name
	{
		get
		{
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			int count = Inputs.Count;
			if (count >= 0 && count < Texts.Count)
			{
				return ((ICFCText)Texts[count]).Text;
			}
			return null;
		}
	}

	public CFCComposerElement()
	{
		_inputs = (ICFCItemList)(object)new CFCItemList();
		_inputs.Owner = this;
		_outputs = (ICFCItemList)(object)new CFCItemList();
		_outputs.Owner = this;
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Output = (ICFCPin)(object)new CFCOutputPin();
		CFCText cFCText = new CFCText
		{
			Modifiable = true
		};
		_texts.Add((ICFCItem)(object)cFCText);
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		ICFCItem obj = _texts[Inputs.Count];
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		if (val != null)
		{
			string text = val.Text;
			if (nLength == 0)
			{
				if (bWord)
				{
					if (nOffset < text.Length)
					{
						int num = TextUtilities.FindWordStart(text, nOffset, null);
						int num2 = TextUtilities.FindWordEnd(text, nOffset, null);
						nOffset = (short)num;
						nLength = num2 - num;
						return text.Substring(nOffset, nLength);
					}
					return null;
				}
				nOffset = 0;
				nLength = text.Length;
				return text;
			}
			nLength = Math.Min(nLength, text.Length + nOffset);
			return text.Substring(nOffset, nLength);
		}
		return null;
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		LDictionary<long, string> lDictionary = new LDictionary<long, string>(1);
		lDictionary.Add(((ICFCItem)Output).Id, GetImplicitVariable(bDecl: true));
		if (builder is ICFCLanguageModelBuilder5)
		{
			return (IStatement)(object)((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateImplicitVariableDeclarations((IDictionary<long, string>)lDictionary, Name, (string)null);
		}
		return (IStatement)(object)builder.CreateImplicitVariableDeclarations((IEnumerable<string>)lDictionary.Values, Name, (string)null);
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		ISequenceStatement val = builder.CreateSequenceStatement();
		if (builder.IsValidTypeSpecification(Name))
		{
			string text = ((APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0) || !APEnvironment.Engine.OEMCustomization.HasValue("CFCObject", "StringComposerNotSupportedForEnums")) ? Strings.ComposerNotSupportedForEnums : APEnvironment.Engine.OEMCustomization.GetStringValue("CFCObject", "StringComposerNotSupportedForEnums"));
			IStatement val2 = builder.CreateNotIsEnumTypeAssertionStatement(Name, text);
			val.AddStatement(val2);
			if (Output.Negated)
			{
				IStatement val3 = builder.CreateErrorStatement(Strings.CannotNegateTheOutputOfAComposer, new object[0]);
				val.AddStatement(val3);
			}
			for (int i = 0; i < Inputs.Count; i++)
			{
				ICFCConnection inputConnection = GetInputConnection(i);
				IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
				if (expressionForItem != null)
				{
					IExpression val4 = builder.CreateCompoAccessExpression(GetImplicitVariable(bDecl: false), GetInputText(i));
					IExpression val5 = expressionForItem;
					if (GetInput(i).Negated)
					{
						val5 = (IExpression)(object)builder.CreateNegatedExpression(val5);
					}
					IStatement val6 = builder.CreateAssignmentStatement(val4, val5, (SetResetRef)0, false);
					val.AddStatement(val6);
				}
			}
		}
		else
		{
			string text2 = string.Format(Strings.UnknownTypeForComposer, Name);
			IStatement val7 = builder.CreateErrorStatement(text2, new object[0]);
			val.AddStatement(val7);
		}
		return (IStatement)(object)val;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		if (nIndex != 0)
		{
			throw new ArgumentOutOfRangeException("nIndex");
		}
		return GetImplicitVariable(bDecl: false);
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		if (index != 0)
		{
			throw new ArgumentOutOfRangeException("index");
		}
		return builder.CreateVariableExpression(GetImplicitVariable(bDecl: false));
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		if (index != 0)
		{
			throw new ArgumentOutOfRangeException("index");
		}
		return true;
	}

	private IInputAssistantCategory[] GetInputAssistantCategories()
	{
		IInputAssistantCategory[] array = (IInputAssistantCategory[])(object)new IInputAssistantCategory[1];
		IStructuredTypesInputAssistantCategory val = APEnvironment.CreateStructuredTypesInputAssistantCategory();
		val.POUTypes = (Operator[])(object)new Operator[2]
		{
			(Operator)103,
			(Operator)88
		};
		((IInputAssistantCategory2)val).SetFlag((CategoryFlags)2, false);
		array[0] = (IInputAssistantCategory)(object)val;
		return array;
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		if (text == null)
		{
			throw new ArgumentNullException("text");
		}
		long num = ((Inputs.Count >= 0 && Inputs.Count < Texts.Count) ? Texts[Inputs.Count].Id : (-1));
		if (((ICFCItem)text).Id != num)
		{
			return null;
		}
		return GetInputAssistantCategories();
	}

	private ICFCPin GetInput(int nIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		return (ICFCPin)_inputs[nIndex];
	}

	private string GetInputText(int nIndex)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		if (nIndex >= 0 && nIndex < Texts.Count)
		{
			return ((ICFCText)Texts[nIndex]).Text;
		}
		return null;
	}

	private string GetImplicitVariable(bool bDecl)
	{
		Debug.Assert(Output != null);
		return Common.GetImplicitVariable(((IEmbeddedObject)base.Object).OwnerObject, ((ICFCItem)Output).Id, bDecl);
	}
}
