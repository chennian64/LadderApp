#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{F5BECF35-B1F3-4274-B411-81D4B63A1516}")]
[StorageVersion("3.3.0.0")]
public class CFCBoxElement : AbstractCFCElement
{
	[DefaultSerialization("EnEno")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bEnEno;

	[DefaultSerialization("KindOfCall")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private KindOfCall _kindOfCall = (KindOfCall)1;

	[DefaultSerialization("ContainsExtensibleInputs")]
	[StorageVersion("3.5.8.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bContainsExtensibleInputs;

	[DefaultSerialization("Forced")]
	[StorageVersion("3.5.11.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bForced;

	private ICFCItemList _inputs;

	private ICFCItemList _outputs;

	private ICFCItemList _texts;

	private ICFCItemList _parameters;

	private ICFCItemList _preparedParameters;

	private static readonly LDictionary<string, OperatorInfo> OPERATORS;

	private bool _bDuringLazyInference;

	public override int MinInputPinCount
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Invalid comparison between Unknown and I4
			if ((int)KindOfCall == 1)
			{
				OperatorInfo operatorInfo = OperatorInfo;
				if (operatorInfo != null)
				{
					return operatorInfo.MinInputPinCount;
				}
				if (IsConversionOperator || IsOverloadedConversionOperator)
				{
					return 1;
				}
			}
			return 0;
		}
	}

	public override int MaxInputPinCount
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0006: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Invalid comparison between Unknown and I4
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_000d: Invalid comparison between Unknown and I4
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Invalid comparison between Unknown and I4
			KindOfCall kindOfCall = KindOfCall;
			if ((int)kindOfCall != 1)
			{
				if ((int)kindOfCall == 7 || (int)kindOfCall == 10)
				{
					return 0;
				}
				return int.MaxValue;
			}
			OperatorInfo operatorInfo = OperatorInfo;
			if (operatorInfo != null)
			{
				return operatorInfo.MaxInputPinCount;
			}
			if (IsConversionOperator || IsOverloadedConversionOperator)
			{
				return 1;
			}
			return 0;
		}
	}

	public override int MinOutputPinCount
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0006: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Invalid comparison between Unknown and I4
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			//IL_0017: Invalid comparison between Unknown and I4
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_000d: Invalid comparison between Unknown and I4
			//IL_0019: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Invalid comparison between Unknown and I4
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Invalid comparison between Unknown and I4
			KindOfCall kindOfCall = KindOfCall;
			if ((int)kindOfCall <= 4)
			{
				if ((int)kindOfCall == 1 || (int)kindOfCall == 4)
				{
					return 1;
				}
			}
			else
			{
				if ((int)kindOfCall == 8)
				{
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						return 0;
					}
					return 1;
				}
				if ((int)kindOfCall == 10)
				{
				}
			}
			return 0;
		}
	}

	public override int MaxOutputPinCount
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0006: Unknown result type (might be due to invalid IL or missing references)
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Invalid comparison between Unknown and I4
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_000d: Invalid comparison between Unknown and I4
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Invalid comparison between Unknown and I4
			KindOfCall kindOfCall = KindOfCall;
			if ((int)kindOfCall != 1)
			{
				if ((int)kindOfCall == 7 || (int)kindOfCall == 10)
				{
					return 0;
				}
				return int.MaxValue;
			}
			return 1;
		}
	}

	public override bool HasEnEno => true;

	public override bool EnEno
	{
		get
		{
			return _bEnEno;
		}
		set
		{
			//IL_002f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0039: Expected O, but got Unknown
			if (value != _bEnEno)
			{
				bool bEnEno = _bEnEno;
				_bEnEno = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "EnEno", (object)bEnEno, (object)_bEnEno));
			}
		}
	}

	public override KindOfCall KindOfCall
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _kindOfCall;
		}
		set
		{
			//IL_0000: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_001e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0025: Unknown result type (might be due to invalid IL or missing references)
			//IL_002f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0039: Expected O, but got Unknown
			if (value != _kindOfCall)
			{
				KindOfCall kindOfCall = _kindOfCall;
				_kindOfCall = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "KindOfCall", (object)kindOfCall, (object)_kindOfCall));
			}
		}
	}

	public override ICFCItemList Inputs => _inputs;

	public override ICFCItemList Outputs => _outputs;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => _parameters;

	public override ICFCItemList PreparedParameters
	{
		get
		{
			return _preparedParameters;
		}
		set
		{
			ThePreparedParameters = value;
		}
	}

	public override ICFCItemList Items => null;

	public override string Declarations
	{
		get
		{
			//IL_0030: Unknown result type (might be due to invalid IL or missing references)
			//IL_0035: Unknown result type (might be due to invalid IL or missing references)
			//IL_0054: Unknown result type (might be due to invalid IL or missing references)
			//IL_0056: Invalid comparison between Unknown and I4
			//IL_0046: Unknown result type (might be due to invalid IL or missing references)
			//IL_0049: Invalid comparison between Unknown and I4
			//IL_0062: Unknown result type (might be due to invalid IL or missing references)
			//IL_0064: Invalid comparison between Unknown and I4
			//IL_0058: Unknown result type (might be due to invalid IL or missing references)
			//IL_005a: Invalid comparison between Unknown and I4
			//IL_004d: Unknown result type (might be due to invalid IL or missing references)
			//IL_0050: Invalid comparison between Unknown and I4
			//IL_004c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0066: Unknown result type (might be due to invalid IL or missing references)
			//IL_0069: Invalid comparison between Unknown and I4
			//IL_005c: Unknown result type (might be due to invalid IL or missing references)
			//IL_005e: Invalid comparison between Unknown and I4
			//IL_0053: Unknown result type (might be due to invalid IL or missing references)
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("VAR\r\n");
			lStringBuilder.Append("\t{implicit on}\r\n");
			string actionName = Common.GetActionName(((IEmbeddedObject)base.Object).OwnerObject);
			KindOfCall val = KindOfCall;
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0))
			{
				if ((int)val == 9)
				{
					val = (KindOfCall)8;
				}
				if ((int)val == 10)
				{
					val = (KindOfCall)1;
				}
			}
			if ((int)val <= 4)
			{
				if ((int)val == 1 || (int)val == 4)
				{
					goto IL_006b;
				}
			}
			else if ((int)val == 8 || (int)val == 9)
			{
				goto IL_006b;
			}
			if (EnEno)
			{
				if (actionName != null)
				{
					lStringBuilder.AppendFormat("\t{{attribute 'action':='{0}'}}\r\n", actionName);
				}
				lStringBuilder.AppendFormat("\t{{attribute 'hide'}} {0}: __LAZY;\r\n", GetImplicitVariable(0, bDecl: true));
			}
			goto IL_00f7;
			IL_00f7:
			lStringBuilder.Append("\t{implicit off}\r\n");
			lStringBuilder.Append("END_VAR");
			return lStringBuilder.ToString();
			IL_006b:
			for (int i = 0; i < Outputs.Count; i++)
			{
				if (actionName != null)
				{
					lStringBuilder.AppendFormat("\t{{attribute 'action':='{0}'}}\r\n", actionName);
				}
				lStringBuilder.AppendFormat("\t{{attribute 'hide'}} {0}: __LAZY;\r\n", GetImplicitVariable(i, bDecl: true));
			}
			goto IL_00f7;
		}
	}

	public override string Statements
	{
		get
		{
			LList<string> lList = new LList<string>();
			ICFCConnection inputConnection = GetInputConnection(0);
			string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
			if (EnEno && text == null)
			{
				string expressionExpectedAtTheInputOfTheBox = Strings.ExpressionExpectedAtTheInputOfTheBox;
				lList.Add(AbstractCFCItem.GetErrorPragma(string.Format(expressionExpectedAtTheInputOfTheBox, "EN", Name)));
			}
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append(base.PositionPragma);
			if (lList.Count == 0)
			{
				string call = GetCall(bNoErrors: false);
				if (EnEno)
				{
					Debug.Assert(text != null);
					if (GetInput(0).Negated)
					{
						lStringBuilder.AppendFormat("IF NOT({0}) THEN {{cfc_conditional_statement}} {{nobp}} {1} {{bp}} END_IF ", text, call);
					}
					else
					{
						lStringBuilder.AppendFormat("IF {0} THEN {{cfc_conditional_statement}} {{nobp}} {1} {{bp}} END_IF ", text, call);
					}
					if (GetOutput(0).Negated ^ GetInput(0).Negated)
					{
						lStringBuilder.AppendFormat("{{nobp}} {0} := NOT({1}); {{bp}} ", GetExpression(0), text);
					}
					else
					{
						lStringBuilder.AppendFormat("{{nobp}} {0} := {1}; {{bp}} ", GetExpression(0), text);
					}
				}
				else
				{
					lStringBuilder.Append(call);
				}
			}
			int num = (EnEno ? (Inputs.Count - 1) : Inputs.Count);
			int num2 = (EnEno ? (Outputs.Count - 1) : Outputs.Count);
			if (num < MinInputPinCount)
			{
				string tooFewInputsForTheBox = Strings.TooFewInputsForTheBox;
				lList.Add(AbstractCFCItem.GetErrorPragma(string.Format(tooFewInputsForTheBox, Name, MinInputPinCount)));
			}
			else if (num > MaxInputPinCount)
			{
				string tooManyInputsForTheBox = Strings.TooManyInputsForTheBox;
				lList.Add(AbstractCFCItem.GetErrorPragma(string.Format(tooManyInputsForTheBox, Name, MaxInputPinCount)));
			}
			if (num2 < MinOutputPinCount)
			{
				string tooFewOutputsForTheBox = Strings.TooFewOutputsForTheBox;
				lList.Add(AbstractCFCItem.GetErrorPragma(string.Format(tooFewOutputsForTheBox, Name, MinOutputPinCount)));
			}
			else if (num2 > MaxOutputPinCount)
			{
				string tooManyOutputsForTheBox = Strings.TooManyOutputsForTheBox;
				lList.Add(AbstractCFCItem.GetErrorPragma(string.Format(tooManyOutputsForTheBox, Name, MaxOutputPinCount)));
			}
			for (int i = 0; i < lList.Count; i++)
			{
				lStringBuilder.Append(lList[i]);
			}
			return lStringBuilder.ToString();
		}
	}

	public override string FullStatementsNotImplicit
	{
		get
		{
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_0050: Unknown result type (might be due to invalid IL or missing references)
			//IL_0052: Unknown result type (might be due to invalid IL or missing references)
			//IL_007c: Expected I4, but got Unknown
			//IL_0042: Unknown result type (might be due to invalid IL or missing references)
			//IL_0045: Invalid comparison between Unknown and I4
			//IL_0049: Unknown result type (might be due to invalid IL or missing references)
			//IL_004c: Invalid comparison between Unknown and I4
			//IL_0048: Unknown result type (might be due to invalid IL or missing references)
			//IL_004f: Unknown result type (might be due to invalid IL or missing references)
			//IL_01cc: Unknown result type (might be due to invalid IL or missing references)
			if (!_bDuringLazyInference)
			{
				_bDuringLazyInference = true;
				try
				{
					ICFCConnection inputConnection = GetInputConnection(0);
					if (inputConnection != null)
					{
						((ICFCItem)inputConnection).GetExpression(0);
					}
					LStringBuilder lStringBuilder = new LStringBuilder();
					KindOfCall val = KindOfCall;
					if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0))
					{
						if ((int)val == 9)
						{
							val = (KindOfCall)8;
						}
						if ((int)val == 10)
						{
							val = (KindOfCall)1;
						}
					}
					switch (val - 1)
					{
					case 2:
					{
						if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) || Common.AvoidImprovedParameterInitialization(OwnerObject))
						{
							for (int i = 0; i < Parameters.Count; i++)
							{
								ICFCParameter parameter = GetParameter(i);
								if (parameter.Value != null && parameter.Value.Trim().Length > 0)
								{
									lStringBuilder.AppendFormat("{0}.{1} := {2}; ", Instance, parameter.Identifier, parameter.Value);
								}
							}
						}
						GetArgListExcludingEN(bNoErrors: true, out var _, out var argList2, out var additionalStatements2);
						lStringBuilder.AppendFormat("{0}({1}); ", Instance, argList2);
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
						{
							lStringBuilder.Append(additionalStatements2);
						}
						lStringBuilder.Append(AssertNameInstanceMatch(bQualifiedActionName: false));
						break;
					}
					case 0:
					{
						OperatorInfo operatorInfo = OperatorInfo;
						if (operatorInfo == null && !IsConversionOperator)
						{
							break;
						}
						LList<string> lList = new LList<string>();
						LList<string> lList2 = null;
						for (int j = (EnEno ? 1 : 0); j < Inputs.Count; j++)
						{
							ICFCConnection inputConnection2 = GetInputConnection(j);
							if (!(inputConnection2 is ICFCItem5))
							{
								return string.Empty;
							}
							string text = ((inputConnection2 != null && inputConnection2 is ICFCItem5) ? ((ICFCItem5)inputConnection2).FullStatementsNotImplicit : null);
							if (text == null)
							{
								text = "ExpressionExpectedAtTheInputOfTheBox2";
							}
							if (text != null)
							{
								if (GetInput(j).Negated)
								{
									lList.Add($"NOT({text})");
								}
								else
								{
									lList.Add(text);
								}
								continue;
							}
							if (lList2 == null)
							{
								lList2 = new LList<string>();
							}
							string stError = string.Format(Strings.ExpressionExpectedAtTheInputOfTheBox2, (j + ((!EnEno) ? 1 : 0)).ToString(), Name);
							lList2.Add(AbstractCFCItem.GetErrorPragma(stError));
						}
						if (lList2 == null || lList2.Count == 0)
						{
							LStringBuilder lStringBuilder2 = new LStringBuilder();
							if (operatorInfo != null && operatorInfo.Infix)
							{
								for (int k = 0; k < lList.Count; k++)
								{
									if (k > 0)
									{
										lStringBuilder2.AppendFormat(" {0} ", operatorInfo.Name);
									}
									if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)0))
									{
										lStringBuilder2.Append(lList[k]);
										continue;
									}
									lStringBuilder2.Append("(");
									lStringBuilder2.Append(lList[k]);
									lStringBuilder2.Append(")");
								}
							}
							else
							{
								for (int l = 0; l < lList.Count; l++)
								{
									if (l > 0)
									{
										lStringBuilder2.Append(", ");
									}
									lStringBuilder2.Append(lList[l]);
								}
								lStringBuilder2 = ((operatorInfo == null) ? new LStringBuilder($"{Name}({lStringBuilder2.ToString()})") : new LStringBuilder($"{operatorInfo.Name}({lStringBuilder2.ToString()})"));
							}
							int num3 = (EnEno ? 1 : 0);
							if (num3 < Outputs.Count)
							{
								if (GetOutput(num3).Negated)
								{
									lStringBuilder.AppendFormat(" NOT({0}) ", lStringBuilder2.ToString());
								}
								else
								{
									lStringBuilder.AppendFormat(" {0} ", lStringBuilder2.ToString());
								}
							}
							break;
						}
						foreach (string item in lList2)
						{
							lStringBuilder.AppendFormat("{0}", item);
						}
						break;
					}
					case 3:
					{
						GetArgListExcludingEN(bNoErrors: true, out var errorList3, out var argList3, out var additionalStatements3);
						if (errorList3 == null || errorList3.Count == 0)
						{
							int mainOutputIndex2 = GetMainOutputIndex();
							if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex2 == -1)
							{
								lStringBuilder.AppendFormat("{0}({1}); ", Name, argList3);
							}
							else
							{
								int num2 = (EnEno ? 1 : 0);
								if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex2 > -1)
								{
									num2 = mainOutputIndex2;
								}
								if (num2 < Outputs.Count)
								{
									if (GetOutput(num2).Negated)
									{
										lStringBuilder.AppendFormat(" NOT({0}({1})) ", Name, argList3);
									}
									else
									{
										lStringBuilder.AppendFormat(" {0}({1}) ", Name, argList3);
									}
								}
							}
							if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
							{
								lStringBuilder.Append(additionalStatements3);
							}
							break;
						}
						foreach (string item2 in errorList3)
						{
							lStringBuilder.AppendFormat("{0}", item2);
						}
						break;
					}
					case 7:
					{
						int num4 = Name.LastIndexOf('.');
						if (num4 < 0)
						{
							break;
						}
						Name.Substring(0, num4);
						string text2 = Name.Substring(num4 + 1);
						GetArgListExcludingEN(bNoErrors: true, out var errorList4, out var argList4, out var additionalStatements4);
						if (errorList4 != null && errorList4.Count != 0)
						{
							break;
						}
						int mainOutputIndex3 = GetMainOutputIndex();
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex3 == -1)
						{
							lStringBuilder.AppendFormat("{0}.{1}({2}) ", Instance, text2, argList4);
						}
						else
						{
							int num5 = (EnEno ? 1 : 0);
							if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex3 > -1)
							{
								num5 = mainOutputIndex3;
							}
							if (num5 < Outputs.Count)
							{
								if (GetOutput(num5).Negated)
								{
									lStringBuilder.AppendFormat("NOT({0}.{1}({2})) ", Instance, text2, argList4);
								}
								else
								{
									lStringBuilder.AppendFormat("{0}.{1}({2}) ", Instance, text2, argList4);
								}
							}
						}
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
						{
							lStringBuilder.Append(additionalStatements4);
						}
						lStringBuilder.Append(AssertNameInstanceMatch(bQualifiedActionName: true));
						break;
					}
					case 8:
					{
						GetArgListExcludingEN(bNoErrors: true, out var errorList, out var argList, out var additionalStatements);
						if (errorList != null && errorList.Count != 0)
						{
							break;
						}
						int num = (EnEno ? 1 : 0);
						int mainOutputIndex = GetMainOutputIndex();
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex > -1)
						{
							num = mainOutputIndex;
						}
						bool flag = !string.IsNullOrEmpty(Instance) && Instance.Trim().Length > 1;
						if (num >= Outputs.Count)
						{
							break;
						}
						if (flag)
						{
							if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex == -1)
							{
								lStringBuilder.AppendFormat("{0}.{1}({2}) ", Instance, Name, argList);
							}
							else if (GetOutput(num).Negated)
							{
								lStringBuilder.AppendFormat(" NOT({0}.{1}({2})) ", Instance, Name, argList);
							}
							else
							{
								lStringBuilder.AppendFormat(" {0}.{1}({2}) ", Instance, Name, argList);
							}
						}
						else if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex == -1)
						{
							lStringBuilder.AppendFormat("{0}({1}) ", Name, argList);
						}
						else if (GetOutput(num).Negated)
						{
							lStringBuilder.AppendFormat(" NOT({0}({1})) ", Name, argList);
						}
						else
						{
							lStringBuilder.AppendFormat(" {0}({1}) ", Name, argList);
						}
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
						{
							lStringBuilder.Append(additionalStatements);
						}
						break;
					}
					}
					return lStringBuilder.ToString();
				}
				finally
				{
					_bDuringLazyInference = false;
				}
			}
			return string.Empty;
		}
	}

	public override string StatementsNoErrors
	{
		get
		{
			ICFCConnection inputConnection = GetInputConnection(0);
			string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : "ExpressionExpectedAtTheInputOfTheBox");
			LStringBuilder lStringBuilder = new LStringBuilder();
			string call = GetCall(bNoErrors: true);
			if (EnEno)
			{
				Debug.Assert(text != null);
				if (GetInput(0).Negated)
				{
					lStringBuilder.AppendFormat("IF NOT({0}) THEN {{cfc_conditional_statement}} {{nobp}} {1} {{bp}} END_IF ", text, call);
				}
				else
				{
					lStringBuilder.AppendFormat("IF {0} THEN {{cfc_conditional_statement}} {{nobp}} {1} {{bp}} END_IF ", text, call);
				}
				if (GetOutput(0).Negated ^ GetInput(0).Negated)
				{
					lStringBuilder.AppendFormat("{{nobp}} {0} := NOT({1}); {{bp}} ", GetExpression(0), text);
				}
				else
				{
					lStringBuilder.AppendFormat("{{nobp}} {0} := {1}; {{bp}} ", GetExpression(0), text);
				}
			}
			else
			{
				lStringBuilder.Append(call);
			}
			return lStringBuilder.ToString();
		}
	}

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => true;

	public override IInputAssistantCategory[] InputAssistantCategories => GetInputAssistantTypeCategories();

	internal string Name
	{
		get
		{
			//IL_0036: Unknown result type (might be due to invalid IL or missing references)
			int num = Inputs.Count + Outputs.Count;
			if (num >= 0 && num < Texts.Count)
			{
				return ((ICFCText)Texts[num]).Text;
			}
			return null;
		}
	}

	internal string Instance
	{
		get
		{
			//IL_0038: Unknown result type (might be due to invalid IL or missing references)
			int num = Inputs.Count + Outputs.Count + 1;
			if (num >= 0 && num < Texts.Count)
			{
				return ((ICFCText)Texts[num]).Text;
			}
			return null;
		}
	}

	private OperatorInfo OperatorInfo
	{
		get
		{
			OPERATORS.TryGetValue(Name.ToUpperInvariant(), out var value);
			return value;
		}
	}

	private bool IsConversionOperator
	{
		get
		{
			string name = Name;
			if (name != null)
			{
				return name.IndexOf("_TO_") >= 0;
			}
			return false;
		}
	}

	private bool IsOverloadedConversionOperator
	{
		get
		{
			string name = Name;
			if (name != null)
			{
				return name.IndexOf("TO_") == 0;
			}
			return false;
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

	[DefaultSerialization("Outputs")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheOutputs
	{
		get
		{
			return _outputs;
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
			if (_outputs != null)
			{
				_outputs.Owner = null;
			}
			_outputs = value;
			_outputs.Owner = this;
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

	[DefaultSerialization("Parameters")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheParameters
	{
		get
		{
			return _parameters;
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
			if (_parameters != null)
			{
				_parameters.Owner = null;
			}
			_parameters = value;
			_parameters.Owner = this;
		}
	}

	[DefaultSerialization("PreparedParameters")]
	[StorageVersion("3.5.7.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	[StorageDefaultValue(null)]
	private ICFCItemList ThePreparedParameters
	{
		get
		{
			return _preparedParameters;
		}
		set
		{
			if (value != null)
			{
				if (_preparedParameters != null)
				{
					_preparedParameters.Owner = null;
				}
				_preparedParameters = value;
				_preparedParameters.Owner = this;
			}
		}
	}

	public override string ParameterInitializationDeclaration
	{
		get
		{
			string result = null;
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) && base.UsesParameterInitialization)
			{
				object owner = base.OwningList.Owner;
				IObject ownerObject = ((IEmbeddedObject)((owner is ICFCImplementationObject) ? owner : null)).OwnerObject;
				Debug.Assert(ownerObject != null);
				if (Common.AvoidImprovedParameterInitialization(ownerObject))
				{
					return null;
				}
				StringBuilder stringBuilder = new StringBuilder();
				stringBuilder.Append("VAR\r\n");
				stringBuilder.Append("\t{implicit on}\r\n");
				stringBuilder.AppendFormat("\t{{attribute 'hide'}}\t{0} : {1} := {2}();\r\n", string.Format(Common.ST_PARAMETERVARIABLE, ownerObject.MetaObject.Name), Common.ST_PARAMETERMETHODRETURNTYPE, string.Format(Common.ST_PARAMETERMETHODNAME, ownerObject.MetaObject.Name));
				stringBuilder.Append("\t{implicit off}\r\n");
				stringBuilder.Append("END_VAR");
				result = stringBuilder.ToString();
			}
			return result;
		}
	}

	private IObject OwnerObject
	{
		get
		{
			if (base.OwningList.Owner is ICFCImplementationObject)
			{
				object owner = base.OwningList.Owner;
				return ((IEmbeddedObject)((owner is ICFCImplementationObject) ? owner : null)).OwnerObject;
			}
			return null;
		}
	}

	public override bool ContainsExtensibleInputs
	{
		get
		{
			return _bContainsExtensibleInputs;
		}
		set
		{
			_bContainsExtensibleInputs = value;
		}
	}

	public override bool CanForceValue => true;

	public override bool Forced
	{
		get
		{
			return _bForced;
		}
		set
		{
			_bForced = value;
		}
	}

	static CFCBoxElement()
	{
		OPERATORS = new LDictionary<string, OperatorInfo>();
		OPERATORS["ADR"] = new OperatorInfo("ADR", bInfix: false, 1, 1);
		OPERATORS["BITADR"] = new OperatorInfo("BITADR", bInfix: false, 1, 1);
		OPERATORS["INDEXOF"] = new OperatorInfo("INDEXOF", bInfix: false, 1, 1);
		OPERATORS["SIZEOF"] = new OperatorInfo("SIZEOF", bInfix: false, 1, 1);
		OPERATORS["INI"] = new OperatorInfo("INI", bInfix: false, 2, 2);
		OPERATORS["ABS"] = new OperatorInfo("ABS", bInfix: false, 1, 1);
		OPERATORS["LIMIT"] = new OperatorInfo("LIMIT", bInfix: false, 3, 3);
		OPERATORS["MIN"] = new OperatorInfo("MIN", bInfix: false, 2, int.MaxValue);
		OPERATORS["MAX"] = new OperatorInfo("MAX", bInfix: false, 2, int.MaxValue);
		OPERATORS["TRUNC"] = new OperatorInfo("TRUNC", bInfix: false, 1, 1);
		OPERATORS["TRUNC_INT"] = new OperatorInfo("TRUNC_INT", bInfix: false, 1, 1);
		OPERATORS["MUX"] = new OperatorInfo("MUX", bInfix: false, 3, int.MaxValue);
		OPERATORS["SEL"] = new OperatorInfo("SEL", bInfix: false, 3, 3);
		OPERATORS["ROL"] = new OperatorInfo("ROL", bInfix: false, 2, 2);
		OPERATORS["ROR"] = new OperatorInfo("ROR", bInfix: false, 2, 2);
		OPERATORS["SHL"] = new OperatorInfo("SHL", bInfix: false, 2, 2);
		OPERATORS["SHR"] = new OperatorInfo("SHR", bInfix: false, 2, 2);
		OPERATORS["EXP"] = new OperatorInfo("EXP", bInfix: false, 1, 1);
		OPERATORS["EXPT"] = new OperatorInfo("EXPT", bInfix: false, 2, 2);
		OPERATORS["SQRT"] = new OperatorInfo("SQRT", bInfix: false, 1, 1);
		OPERATORS["LN"] = new OperatorInfo("LN", bInfix: false, 1, 1);
		OPERATORS["LOG"] = new OperatorInfo("LOG", bInfix: false, 1, 1);
		OPERATORS["SIN"] = new OperatorInfo("SIN", bInfix: false, 1, 1);
		OPERATORS["COS"] = new OperatorInfo("COS", bInfix: false, 1, 1);
		OPERATORS["TAN"] = new OperatorInfo("TAN", bInfix: false, 1, 1);
		OPERATORS["ASIN"] = new OperatorInfo("ASIN", bInfix: false, 1, 1);
		OPERATORS["ACOS"] = new OperatorInfo("ACOS", bInfix: false, 1, 1);
		OPERATORS["ATAN"] = new OperatorInfo("ATAN", bInfix: false, 1, 1);
		OPERATORS["ADD"] = new OperatorInfo("+", bInfix: true, 2, int.MaxValue);
		OPERATORS["+"] = new OperatorInfo("+", bInfix: true, 2, int.MaxValue);
		OPERATORS["SUB"] = new OperatorInfo("-", bInfix: true, 2, 2);
		OPERATORS["-"] = new OperatorInfo("-", bInfix: true, 2, 2);
		OPERATORS["MUL"] = new OperatorInfo("*", bInfix: true, 2, int.MaxValue);
		OPERATORS["*"] = new OperatorInfo("*", bInfix: true, 2, int.MaxValue);
		OPERATORS["**"] = new OperatorInfo("**", bInfix: true, 2, 2);
		OPERATORS["DIV"] = new OperatorInfo("/", bInfix: true, 2, 2);
		OPERATORS["/"] = new OperatorInfo("/", bInfix: true, 2, 2);
		OPERATORS["MOD"] = new OperatorInfo("MOD", bInfix: true, 2, 2);
		OPERATORS["AND"] = new OperatorInfo("AND", bInfix: true, 2, int.MaxValue);
		OPERATORS["&"] = new OperatorInfo("AND", bInfix: true, 2, int.MaxValue);
		OPERATORS["ANDN"] = new OperatorInfo("ANDN", bInfix: false, 2, int.MaxValue);
		OPERATORS["OR"] = new OperatorInfo("OR", bInfix: true, 2, int.MaxValue);
		OPERATORS["|"] = new OperatorInfo("OR", bInfix: true, 2, int.MaxValue);
		OPERATORS["ORN"] = new OperatorInfo("ORN", bInfix: false, 2, int.MaxValue);
		OPERATORS["XOR"] = new OperatorInfo("XOR", bInfix: true, 2, int.MaxValue);
		OPERATORS["XORN"] = new OperatorInfo("XORN", bInfix: false, 2, int.MaxValue);
		OPERATORS["NOT"] = new OperatorInfo("NOT", bInfix: false, 1, 1);
		OPERATORS["EQ"] = new OperatorInfo("=", bInfix: true, 2, 2);
		OPERATORS["="] = new OperatorInfo("=", bInfix: true, 2, 2);
		OPERATORS["NE"] = new OperatorInfo("<>", bInfix: true, 2, 2);
		OPERATORS["<>"] = new OperatorInfo("<>", bInfix: true, 2, 2);
		OPERATORS["GE"] = new OperatorInfo(">=", bInfix: true, 2, 2);
		OPERATORS[">="] = new OperatorInfo(">=", bInfix: true, 2, 2);
		OPERATORS["GT"] = new OperatorInfo(">", bInfix: true, 2, 2);
		OPERATORS[">"] = new OperatorInfo(">", bInfix: true, 2, 2);
		OPERATORS["LE"] = new OperatorInfo("<=", bInfix: true, 2, 2);
		OPERATORS["<="] = new OperatorInfo("<=", bInfix: true, 2, 2);
		OPERATORS["LT"] = new OperatorInfo("<", bInfix: true, 2, 2);
		OPERATORS["<"] = new OperatorInfo("<", bInfix: true, 2, 2);
		OPERATORS["MOVE"] = new OperatorInfo(":=", bInfix: true, 1, 1);
		OPERATORS[":="] = new OperatorInfo(":=", bInfix: true, 1, 1);
		OPERATORS["TIME"] = new OperatorInfo("TIME", bInfix: false, 0, 0);
		OPERATORS["AND_THEN"] = new OperatorInfo("AND_THEN", bInfix: true, 2, int.MaxValue);
		OPERATORS["OR_ELSE"] = new OperatorInfo("OR_ELSE", bInfix: true, 2, int.MaxValue);
		OPERATORS["__QUERYINTERFACE"] = new OperatorInfo("__QUERYINTERFACE", bInfix: false, 2, 2);
		OPERATORS["__QUERYPOINTER"] = new OperatorInfo("__QUERYPOINTER", bInfix: false, 2, 2);
	}

	public CFCBoxElement()
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		TheInputs = (ICFCItemList)(object)new CFCItemList();
		TheOutputs = (ICFCItemList)(object)new CFCItemList();
		TheTexts = (ICFCItemList)(object)new CFCItemList();
		TheParameters = (ICFCItemList)(object)new CFCItemList();
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		ICFCItem obj = _texts[Inputs.Count + Outputs.Count];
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
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Invalid comparison between Unknown and I4
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Invalid comparison between Unknown and I4
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Invalid comparison between Unknown and I4
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Invalid comparison between Unknown and I4
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Invalid comparison between Unknown and I4
		string actionName = Common.GetActionName(((IEmbeddedObject)base.Object).OwnerObject);
		LDictionary<long, string> lDictionary = null;
		KindOfCall kindOfCall = KindOfCall;
		if ((int)kindOfCall <= 4)
		{
			if ((int)kindOfCall == 1 || (int)kindOfCall == 4)
			{
				goto IL_0031;
			}
		}
		else if ((int)kindOfCall == 8 || (int)kindOfCall == 9)
		{
			goto IL_0031;
		}
		if (EnEno)
		{
			lDictionary = new LDictionary<long, string>(1);
			ICFCPin output = GetOutput(0);
			Debug.Assert(output != null);
			lDictionary.Add(((ICFCItem)output).Id, GetImplicitVariable(0, bDecl: true));
			if (builder is ICFCLanguageModelBuilder5)
			{
				return (IStatement)(object)((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateImplicitVariableDeclarations((IDictionary<long, string>)lDictionary, (string)null, actionName);
			}
			return (IStatement)(object)builder.CreateImplicitVariableDeclarations((IEnumerable<string>)lDictionary.Values, (string)null, actionName);
		}
		return null;
		IL_0031:
		lDictionary = new LDictionary<long, string>(Outputs.Count);
		for (int i = 0; i < Outputs.Count; i++)
		{
			ICFCPin output2 = GetOutput(i);
			Debug.Assert(output2 != null);
			lDictionary.Add(((ICFCItem)output2).Id, GetImplicitVariable(i, bDecl: true));
		}
		if (builder is ICFCLanguageModelBuilder5)
		{
			return (IStatement)(object)((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateImplicitVariableDeclarations((IDictionary<long, string>)lDictionary, (string)null, actionName);
		}
		return (IStatement)(object)builder.CreateImplicitVariableDeclarations((IEnumerable<string>)lDictionary.Values, (string)null, actionName);
	}

	public override string GetExpression(int nIndex)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Expected I4, but got Unknown
		if (nIndex == 0 && EnEno)
		{
			return GetImplicitVariable(nIndex, bDecl: false);
		}
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 1)
		{
		case 1:
			if (GetOutput(nIndex).Negated)
			{
				return $"NOT({Name}.{GetOutputText(nIndex)})";
			}
			return $"{Name}.{GetOutputText(nIndex)}";
		case 4:
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
			{
				int num = Name.IndexOf('.');
				string arg = ((num < 0) ? Name : Name.Substring(0, num));
				if (GetOutput(nIndex).Negated)
				{
					return $"NOT({arg}.{GetOutputText(nIndex)})";
				}
				return $"{arg}.{GetOutputText(nIndex)}";
			}
			if (GetOutput(nIndex).Negated)
			{
				return $"NOT({Name}.{GetOutputText(nIndex)})";
			}
			return $"{Name}.{GetOutputText(nIndex)}";
		case 2:
		case 5:
			if (GetOutput(nIndex).Negated)
			{
				return $"NOT({Instance}.{GetOutputText(nIndex)})";
			}
			return $"{Instance}.{GetOutputText(nIndex)}";
		case 0:
		case 3:
		case 7:
		case 8:
			return GetImplicitVariable(nIndex, bDecl: false);
		case 6:
			Debug.Fail("There are no outputs for local actions!");
			return null;
		default:
			return string.Empty;
		}
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected I4, but got Unknown
		if (index == 0 && EnEno)
		{
			string implicitVariable = GetImplicitVariable(index, bDecl: false);
			return builder.CreateVariableExpression(implicitVariable);
		}
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 1)
		{
		case 1:
		{
			IExpression val2 = builder.CreateCompoAccessExpression(Name, GetOutputText(index));
			if (GetOutput(index).Negated)
			{
				val2 = (IExpression)(object)builder.CreateNegatedExpression(val2);
			}
			return val2;
		}
		case 4:
		{
			int num = Name.IndexOf('.');
			string text = ((num < 0) ? Name : Name.Substring(0, num));
			IExpression val3 = builder.CreateCompoAccessExpression(text, GetOutputText(index));
			if (GetOutput(index).Negated)
			{
				val3 = (IExpression)(object)builder.CreateNegatedExpression(val3);
			}
			return val3;
		}
		case 2:
		case 5:
		{
			IExpression val = builder.CreateCompoAccessExpression(Instance, GetOutputText(index));
			if (GetOutput(index).Negated)
			{
				val = (IExpression)(object)builder.CreateNegatedExpression(val);
			}
			return val;
		}
		case 0:
		case 3:
		case 7:
		case 8:
			return builder.CreateVariableExpression(GetImplicitVariable(index, bDecl: false));
		case 6:
			Debug.Fail("There are no outputs for local actions!");
			return null;
		default:
			return null;
		}
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Expected I4, but got Unknown
		if (index == 0 && EnEno)
		{
			return true;
		}
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 1)
		{
		default:
			return false;
		case 0:
		case 3:
		case 7:
		case 8:
			return true;
		}
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		LList<IStatement> lList = new LList<IStatement>();
		ICFCConnection inputConnection = GetInputConnection(0);
		IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
		if (EnEno && expressionForItem == null)
		{
			IStatement item = builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheBox, new object[2] { "EN", Name });
			lList.Add(item);
		}
		ISequenceStatement val = builder.CreateSequenceStatement();
		if (lList.Count == 0)
		{
			IStatement callStatement = GetCallStatement(builder, noErrors: false);
			if (EnEno)
			{
				Debug.Assert(expressionForItem != null);
				IExpression val2 = expressionForItem;
				if (GetInput(0).Negated)
				{
					val2 = (IExpression)(object)builder.CreateNegatedExpression(val2);
				}
				IStatement val3 = (IStatement)(object)builder.CreateIfStatement(val2, callStatement);
				val.AddStatement(val3);
				IExpression expression = GetExpression(builder, 0);
				IExpression val4 = expressionForItem;
				if (GetOutput(0).Negated ^ GetInput(0).Negated)
				{
					val4 = (IExpression)(object)builder.CreateNegatedExpression(val4);
				}
				IStatement val5 = builder.CreateAssignmentStatement(expression, val4, (SetResetRef)0, true);
				val.AddStatement(val5);
			}
			else
			{
				val.AddStatement(callStatement);
			}
		}
		int num = (EnEno ? (Inputs.Count - 1) : Inputs.Count);
		int num2 = (EnEno ? (Outputs.Count - 1) : Outputs.Count);
		if (num < MinInputPinCount)
		{
			IStatement item2 = builder.CreateErrorStatement(Strings.TooFewInputsForTheBox, new object[2] { Name, MinInputPinCount });
			lList.Add(item2);
		}
		else if (num > MaxInputPinCount)
		{
			IStatement item3 = builder.CreateErrorStatement(Strings.TooManyInputsForTheBox, new object[2] { Name, MaxInputPinCount });
			lList.Add(item3);
		}
		if (num2 < MinOutputPinCount)
		{
			IStatement item4 = builder.CreateErrorStatement(Strings.TooFewOutputsForTheBox, new object[2] { Name, MinOutputPinCount });
			lList.Add(item4);
		}
		else if (num2 > MaxOutputPinCount)
		{
			IStatement item5 = builder.CreateErrorStatement(Strings.TooManyOutputsForTheBox, new object[2] { Name, MaxOutputPinCount });
			lList.Add(item5);
		}
		foreach (IStatement item6 in lList)
		{
			val.AddStatement(item6);
		}
		return (IStatement)(object)val;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	private IInputAssistantCategory[] GetInputAssistantTypeCategories()
	{
		IInputAssistantCategory[] array = (IInputAssistantCategory[])(object)new IInputAssistantCategory[4];
		IStructuredTypesInputAssistantCategory val = APEnvironment.CreateStructuredTypesInputAssistantCategory();
		((IInputAssistantCategory)val).Name = Strings.Functionblocks;
		((IInputAssistantCategory2)val).SetFlag((CategoryFlags)2, false);
		val.POUTypes = (Operator[])(object)new Operator[4]
		{
			(Operator)88,
			(Operator)119,
			(Operator)118,
			(Operator)60
		};
		array[0] = (IInputAssistantCategory)(object)val;
		IPOUsInputAssistantCategory val2 = APEnvironment.CreatePOUsInputAssistantCategory();
		((IInputAssistantCategory2)val2).SetFlag((CategoryFlags)32, false);
		array[1] = (IInputAssistantCategory)(object)val2;
		array[2] = (IInputAssistantCategory)(object)APEnvironment.CreateFBDImplementationKeywordsInputAssistantCategory();
		array[3] = (IInputAssistantCategory)(object)APEnvironment.CreateConversionOperatorsInputAssistantCategory();
		return array;
	}

	private IInputAssistantCategory[] GetInputAssistantInstanceCategories()
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Expected O, but got Unknown
		IInputAssistantCategory[] array = new IInputAssistantCategory[1];
		IInstanceCallsInputAssistantCategory val = APEnvironment.CreateInstanceCallsInputAssistantCategory();
		((IInputAssistantCategory)val).Name = Strings.Instances;
		((IInputAssistantCategory2)val).SetFlag((CategoryFlags)32, false);
		val.CallbackSubSignature = new AcceptSubSignatureEventHandler(OnInputAssistantInstanceCallsAcceptSubSignature);
		array[0] = (IInputAssistantCategory)val;
		return (IInputAssistantCategory[])(object)array;
	}

	private bool OnInputAssistantInstanceCallsAcceptSubSignature(IPreCompileContext pcc, ISignature signature, ISignature signSub)
	{
		return false;
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		if (text == null)
		{
			throw new ArgumentNullException("text");
		}
		int num = Inputs.Count + Outputs.Count;
		int num2 = Inputs.Count + Outputs.Count + 1;
		long num3 = ((num >= 0 && num < Texts.Count) ? Texts[num].Id : (-1));
		long num4 = ((num2 >= 0 && num2 < Texts.Count) ? Texts[num2].Id : (-1));
		if (((ICFCItem)text).Id == num3)
		{
			return GetInputAssistantTypeCategories();
		}
		if (((ICFCItem)text).Id == num4)
		{
			return GetInputAssistantInstanceCategories();
		}
		return null;
	}

	private ICFCPin GetInput(int nIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		return (ICFCPin)_inputs[nIndex];
	}

	private ICFCPin GetOutput(int nIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		return (ICFCPin)_outputs[nIndex];
	}

	private ICFCParameter GetParameter(int nIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		return (ICFCParameter)_parameters[nIndex];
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

	private ICFCText GetInputCFCText(int nIndex)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Expected O, but got Unknown
		if (nIndex >= 0 && nIndex < Texts.Count)
		{
			return (ICFCText)Texts[nIndex];
		}
		return null;
	}

	private string GetOutputText(int nIndex)
	{
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		nIndex += Inputs.Count;
		if (nIndex >= 0 && nIndex < Texts.Count)
		{
			return ((ICFCText)Texts[nIndex]).Text;
		}
		return null;
	}

	private ICFCText GetOutputCFCText(int nIndex)
	{
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Expected O, but got Unknown
		nIndex += Inputs.Count;
		if (nIndex >= 0 && nIndex < Texts.Count)
		{
			return (ICFCText)Texts[nIndex];
		}
		return null;
	}

	private void GetArgListExcludingEN(bool bNoErrors, out LList<string> errorList, out string argList, out string additionalStatements)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Expected I4, but got Unknown
		//IL_0535: Unknown result type (might be due to invalid IL or missing references)
		//IL_053a: Unknown result type (might be due to invalid IL or missing references)
		//IL_04b0: Unknown result type (might be due to invalid IL or missing references)
		//IL_04b7: Invalid comparison between Unknown and I4
		errorList = null;
		LStringBuilder lStringBuilder = new LStringBuilder();
		LStringBuilder lStringBuilder2 = new LStringBuilder();
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 2)
		{
		case 0:
		case 1:
		case 3:
		case 4:
		{
			bool flag3 = true;
			for (int l = (EnEno ? 1 : 0); l < Inputs.Count; l++)
			{
				ICFCConnection inputConnection2 = GetInputConnection(l);
				string text2 = ((inputConnection2 != null) ? ((ICFCItem)inputConnection2).GetExpression(0) : null);
				if (text2 != null)
				{
					if (flag3)
					{
						flag3 = false;
					}
					else
					{
						lStringBuilder.Append(", ");
					}
					if (GetInput(l).Negated)
					{
						lStringBuilder.AppendFormat("{0} := NOT({1})", GetInputText(l), text2);
					}
					else
					{
						lStringBuilder.AppendFormat("{0} := {1}", GetInputText(l), text2);
					}
				}
			}
			break;
		}
		case 2:
		case 6:
		case 7:
		{
			bool flag = true;
			bool flag2 = _bContainsExtensibleInputs && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0);
			for (int i = (EnEno ? 1 : 0); i < Inputs.Count; i++)
			{
				ICFCConnection inputConnection = GetInputConnection(i);
				string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
				if (bNoErrors && text == null)
				{
					text = "ExpressionExpectedAtTheInputOfTheBox";
				}
				if (text != null)
				{
					if (flag)
					{
						flag = false;
					}
					else
					{
						lStringBuilder.Append(", ");
					}
					if (flag2)
					{
						if (GetInput(i).Negated)
						{
							lStringBuilder.AppendFormat("NOT({})", text);
						}
						else
						{
							lStringBuilder.AppendFormat("{0}", text);
						}
					}
					else if (GetInput(i).Negated)
					{
						lStringBuilder.AppendFormat("{0} := NOT({1})", GetInputText(i), text);
					}
					else
					{
						lStringBuilder.AppendFormat("{0} := {1}", GetInputText(i), text);
					}
				}
				else
				{
					if (errorList == null)
					{
						errorList = new LList<string>();
					}
					string stError = string.Format(Strings.ExpressionExpectedAtTheInputOfTheBox, GetInputText(i), Name);
					errorList.Add(AbstractCFCItem.GetErrorPragma(stError));
				}
			}
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0))
			{
				int mainOutputIndex = GetMainOutputIndex();
				for (int j = (EnEno ? 1 : 0); j < Outputs.Count; j++)
				{
					if (j == mainOutputIndex)
					{
						continue;
					}
					if (flag)
					{
						flag = false;
					}
					else
					{
						lStringBuilder.Append(", ");
					}
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						lStringBuilder.AppendFormat("{0} => {1}", GetOutputText(j), GetExpression(j));
						if (GetOutput(j).Negated)
						{
							lStringBuilder2.AppendFormat("{0} := NOT({0}); ", GetExpression(j));
						}
					}
					else if (GetOutput(j).Negated)
					{
						lStringBuilder.AppendFormat("NOT({0}) => {1}", GetOutputText(j), GetExpression(j));
					}
					else
					{
						lStringBuilder.AppendFormat("{0} => {1}", GetOutputText(j), GetExpression(j));
					}
				}
			}
			else
			{
				for (int k = ((!EnEno) ? 1 : 2); k < Outputs.Count; k++)
				{
					if (flag)
					{
						flag = false;
					}
					else
					{
						lStringBuilder.Append(", ");
					}
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						lStringBuilder.AppendFormat("{0} => {1}", GetOutputText(k), GetExpression(k));
						if (GetOutput(k).Negated)
						{
							lStringBuilder2.AppendFormat("{0} := NOT({0}); ", GetExpression(k));
						}
					}
					else if (GetOutput(k).Negated)
					{
						lStringBuilder.AppendFormat("NOT({0}) => {1}", GetOutputText(k), GetExpression(k));
					}
					else
					{
						lStringBuilder.AppendFormat("{0} => {1}", GetOutputText(k), GetExpression(k));
					}
				}
			}
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0) && (int)KindOfCall == 9 && !string.IsNullOrEmpty(Instance) && Instance.Trim().Length > 0 && Instance.ToUpperInvariant() != "SUPER^" && Instance.ToUpperInvariant() != "THIS^")
			{
				if (errorList == null)
				{
					errorList = new LList<string>();
				}
				string superOrThisExpected = Strings.SuperOrThisExpected;
				errorList.Add(AbstractCFCItem.GetErrorPragma(superOrThisExpected));
			}
			break;
		}
		default:
			kindOfCall = KindOfCall;
			Debug.Fail("No arglist for this kind of call: " + ((object)(KindOfCall)(ref kindOfCall)).ToString());
			break;
		}
		argList = lStringBuilder.ToString();
		additionalStatements = lStringBuilder2.ToString();
	}

	private string GetCall(bool bNoErrors)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Expected I4, but got Unknown
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Invalid comparison between Unknown and I4
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Invalid comparison between Unknown and I4
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		LStringBuilder lStringBuilder = new LStringBuilder();
		KindOfCall val = KindOfCall;
		if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)1, (ushort)0))
		{
			if ((int)val == 9)
			{
				val = (KindOfCall)8;
			}
			if ((int)val == 10)
			{
				val = (KindOfCall)1;
			}
		}
		switch (val - 1)
		{
		case 1:
		case 4:
		{
			GetArgListExcludingEN(bNoErrors, out var _, out var argList4, out var additionalStatements4);
			lStringBuilder.AppendFormat("{0}({1}); ", Name, argList4);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
			{
				lStringBuilder.Append(additionalStatements4);
			}
			break;
		}
		case 2:
		{
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) || Common.AvoidImprovedParameterInitialization(OwnerObject))
			{
				for (int m = 0; m < Parameters.Count; m++)
				{
					ICFCParameter parameter2 = GetParameter(m);
					if (parameter2.Value != null && parameter2.Value.Trim().Length > 0)
					{
						lStringBuilder.AppendFormat("{0}.{1} := {2}; ", Instance, parameter2.Identifier, parameter2.Value);
					}
				}
			}
			GetArgListExcludingEN(bNoErrors, out var _, out var argList5, out var additionalStatements5);
			lStringBuilder.AppendFormat("{0}({1}); ", Instance, argList5);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
			{
				lStringBuilder.Append(additionalStatements5);
			}
			lStringBuilder.Append(AssertNameInstanceMatch(bQualifiedActionName: false));
			break;
		}
		case 5:
		{
			int num5 = Name.LastIndexOf('.');
			if (num5 >= 0)
			{
				Name.Substring(0, num5);
				string text3 = Name.Substring(num5 + 1);
				if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) || Common.AvoidImprovedParameterInitialization(OwnerObject))
				{
					for (int l = 0; l < Parameters.Count; l++)
					{
						ICFCParameter parameter = GetParameter(l);
						if (parameter.Value != null && parameter.Value.Trim().Length > 0)
						{
							lStringBuilder.AppendFormat("{0}.{1} := {2}; ", Instance, parameter.Identifier, parameter.Value);
						}
					}
				}
				GetArgListExcludingEN(bNoErrors, out var _, out var argList3, out var additionalStatements3);
				lStringBuilder.AppendFormat("{0}.{1}({2}); ", Instance, text3, argList3);
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
				{
					lStringBuilder.Append(additionalStatements3);
				}
				lStringBuilder.Append(AssertNameInstanceMatch(bQualifiedActionName: true));
			}
			else if (!bNoErrors)
			{
				string stError5 = string.Format(Strings.InvalidActionIdentifier, Name);
				lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(stError5));
			}
			break;
		}
		case 6:
			lStringBuilder.AppendFormat("{0}(); ", Name);
			break;
		case 3:
		{
			GetArgListExcludingEN(bNoErrors, out var errorList6, out var argList6, out var additionalStatements6);
			if (errorList6 == null || errorList6.Count == 0)
			{
				int mainOutputIndex3 = GetMainOutputIndex();
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex3 == -1)
				{
					lStringBuilder.AppendFormat("{0}({1}); ", Name, argList6);
				}
				else
				{
					int num6 = (EnEno ? 1 : 0);
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex3 > -1)
					{
						num6 = mainOutputIndex3;
					}
					if (num6 < Outputs.Count)
					{
						if (GetOutput(num6).Negated)
						{
							lStringBuilder.AppendFormat("{0} := NOT({1}({2})); ", GetExpression(num6), Name, argList6);
						}
						else
						{
							lStringBuilder.AppendFormat("{0} := {1}({2}); ", GetExpression(num6), Name, argList6);
						}
					}
				}
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
				{
					lStringBuilder.Append(additionalStatements6);
				}
				break;
			}
			foreach (string item in errorList6)
			{
				lStringBuilder.AppendFormat("{0}", item);
			}
			break;
		}
		case 7:
		{
			int num3 = Name.LastIndexOf('.');
			if (num3 >= 0)
			{
				Name.Substring(0, num3);
				string text2 = Name.Substring(num3 + 1);
				GetArgListExcludingEN(bNoErrors, out var errorList2, out var argList2, out var additionalStatements2);
				if (errorList2 == null || errorList2.Count == 0)
				{
					int mainOutputIndex2 = GetMainOutputIndex();
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex2 == -1)
					{
						lStringBuilder.AppendFormat("{0}.{1}({2}); ", Instance, text2, argList2);
					}
					else
					{
						int num4 = (EnEno ? 1 : 0);
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex2 > -1)
						{
							num4 = mainOutputIndex2;
						}
						if (num4 < Outputs.Count)
						{
							if (GetOutput(num4).Negated)
							{
								lStringBuilder.AppendFormat("{0} := NOT({1}.{2}({3})); ", GetExpression(num4), Instance, text2, argList2);
							}
							else
							{
								lStringBuilder.AppendFormat("{0} := {1}.{2}({3}); ", GetExpression(num4), Instance, text2, argList2);
							}
						}
					}
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						lStringBuilder.Append(additionalStatements2);
					}
					lStringBuilder.Append(AssertNameInstanceMatch(bQualifiedActionName: true));
					break;
				}
				foreach (string item2 in errorList2)
				{
					lStringBuilder.AppendFormat("{0}", item2);
				}
			}
			else if (!bNoErrors)
			{
				string stError4 = string.Format(Strings.InvalidMethodIdentifier, Name);
				lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(stError4));
			}
			break;
		}
		case 0:
		{
			OperatorInfo operatorInfo = OperatorInfo;
			if (operatorInfo != null || IsConversionOperator || IsOverloadedConversionOperator)
			{
				LList<string> lList = new LList<string>();
				LList<string> lList2 = null;
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)4, (ushort)0) && Common.IsShortCircuitOperator(operatorInfo))
				{
					if (lList2 == null)
					{
						lList2 = new LList<string>();
					}
					lList2.Add(AbstractCFCItem.GetErrorPragma(Strings.ShortCircuitingOperatorNotSupported));
				}
				for (int i = (EnEno ? 1 : 0); i < Inputs.Count; i++)
				{
					ICFCConnection inputConnection = GetInputConnection(i);
					string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
					if (text == null && bNoErrors)
					{
						text = "ExpressionExpectedAtTheInputOfTheBox2";
					}
					if (text != null)
					{
						if (GetInput(i).Negated)
						{
							lList.Add($"NOT({text})");
						}
						else
						{
							lList.Add(text);
						}
						continue;
					}
					if (lList2 == null)
					{
						lList2 = new LList<string>();
					}
					string stError2 = string.Format(Strings.ExpressionExpectedAtTheInputOfTheBox2, (i + ((!EnEno) ? 1 : 0)).ToString(), Name);
					lList2.Add(AbstractCFCItem.GetErrorPragma(stError2));
				}
				if (lList2 == null || lList2.Count == 0)
				{
					LStringBuilder lStringBuilder2 = new LStringBuilder();
					if (operatorInfo != null && operatorInfo.Infix)
					{
						for (int j = 0; j < lList.Count; j++)
						{
							if (j > 0)
							{
								lStringBuilder2.AppendFormat(" {0} ", operatorInfo.Name);
							}
							if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)0))
							{
								lStringBuilder2.Append(lList[j]);
								continue;
							}
							lStringBuilder2.Append("(");
							lStringBuilder2.Append(lList[j]);
							lStringBuilder2.Append(")");
						}
					}
					else
					{
						for (int k = 0; k < lList.Count; k++)
						{
							if (k > 0)
							{
								lStringBuilder2.Append(", ");
							}
							lStringBuilder2.Append(lList[k]);
						}
						lStringBuilder2 = ((operatorInfo == null) ? new LStringBuilder($"{Name}({lStringBuilder2.ToString()})") : new LStringBuilder($"{operatorInfo.Name}({lStringBuilder2.ToString()})"));
					}
					int num2 = (EnEno ? 1 : 0);
					if (num2 < Outputs.Count)
					{
						if (GetOutput(num2).Negated)
						{
							lStringBuilder.AppendFormat("{0} := NOT({1}); ", GetExpression(num2), lStringBuilder2.ToString());
						}
						else
						{
							lStringBuilder.AppendFormat("{0} := {1}; ", GetExpression(num2), lStringBuilder2.ToString());
						}
					}
					break;
				}
				foreach (string item3 in lList2)
				{
					lStringBuilder.AppendFormat("{0}", item3);
				}
			}
			else if (!bNoErrors)
			{
				string stError3 = string.Format(Strings.UnknownOperator, Name);
				lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(stError3));
			}
			break;
		}
		case 8:
		{
			GetArgListExcludingEN(bNoErrors, out var errorList, out var argList, out var additionalStatements);
			if (errorList == null || errorList.Count == 0)
			{
				int num = (EnEno ? 1 : 0);
				int mainOutputIndex = GetMainOutputIndex();
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex > -1)
				{
					num = mainOutputIndex;
				}
				bool flag = !string.IsNullOrEmpty(Instance) && Instance.Trim().Length > 1;
				if (num < Outputs.Count)
				{
					if (flag)
					{
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex == -1)
						{
							lStringBuilder.AppendFormat("{0}.{1}({2}); ", Instance, Name, argList);
						}
						else if (GetOutput(num).Negated)
						{
							lStringBuilder.AppendFormat("{0} := NOT({1}.{2}({3})); ", GetExpression(num), Instance, Name, argList);
						}
						else
						{
							lStringBuilder.AppendFormat("{0} := {1}.{2}({3}); ", GetExpression(num), Instance, Name, argList);
						}
					}
					else if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)3, (ushort)0) && mainOutputIndex == -1)
					{
						lStringBuilder.AppendFormat("{0}({1}); ", Name, argList);
					}
					else if (GetOutput(num).Negated)
					{
						lStringBuilder.AppendFormat("{0} := NOT({1}({2})); ", GetExpression(num), Name, argList);
					}
					else
					{
						lStringBuilder.AppendFormat("{0} := {1}({2}); ", GetExpression(num), Name, argList);
					}
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						lStringBuilder.Append(additionalStatements);
					}
				}
				else if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0))
				{
					lStringBuilder.AppendFormat("{0}(); ", Name);
				}
				break;
			}
			foreach (string item4 in errorList)
			{
				lStringBuilder.AppendFormat("{0}", item4);
			}
			break;
		}
		case 9:
			lStringBuilder.AppendFormat("{0}();", Name);
			break;
		default:
		{
			string stError = string.Format(Strings.UnknownKindOfCall, Name);
			lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(stError));
			break;
		}
		}
		return lStringBuilder.ToString();
	}

	private IStatement GetCallStatement(ICFCLanguageModelBuilder builder, bool noErrors)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Expected I4, but got Unknown
		//IL_026e: Unknown result type (might be due to invalid IL or missing references)
		LList<IStatement> lList = new LList<IStatement>();
		bool flag = _bContainsExtensibleInputs && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0) && builder is ICFCLanguageModelBuilder5;
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 1)
		{
		case 1:
		case 4:
		{
			List<IAssignmentExpression> inputAssignmentsExcludingEN = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
			List<IOutputAssignmentExpression> outputAssignmentsExcludingENO2 = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
			return builder.CreateCallStatement((IExpression)null, false, Name, inputAssignmentsExcludingEN, outputAssignmentsExcludingENO2);
		}
		case 2:
		{
			ISequenceStatement val2 = builder.CreateSequenceStatement();
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) || Common.AvoidImprovedParameterInitialization(OwnerObject))
			{
				for (int i = 0; i < Parameters.Count; i++)
				{
					ICFCParameter parameter = GetParameter(i);
					if (parameter.Value != null && parameter.Value.Trim().Length > 0)
					{
						IExpression val3 = builder.CreateCompoAccessExpression(Instance, parameter.Identifier);
						IExpression val4 = builder.CreateExpression(parameter.Value);
						IStatement val5 = builder.CreateAssignmentStatement(val3, val4, (SetResetRef)0, false);
						val2.AddStatement(val5);
					}
				}
			}
			List<IAssignmentExpression> inputAssignmentsExcludingEN2 = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)50) && builder is ICFCLanguageModelBuilder2)
			{
				foreach (IAssignmentExpression item in inputAssignmentsExcludingEN2.Where((IAssignmentExpression p) => ((IEnumerable)Parameters).Cast<ICFCParameter>().Any((ICFCParameter q) => q.Identifier == ((IExprement)p.LValue).ToString())))
				{
					val2.AddStatement(((ICFCLanguageModelBuilder2)((builder is ICFCLanguageModelBuilder2) ? builder : null)).CreateWarningStatement(Strings.InputAlreadyDefinedByAParameter, new object[1] { ((IExprement)item.LValue).ToString() }));
				}
			}
			List<IOutputAssignmentExpression> outputAssignmentsExcludingENO3 = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
			IStatement val6 = null;
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0) && Forced && builder is ICFCLanguageModelBuilder6)
			{
				List<IAssignmentExpression> inputAssignmentsExcludingEN3 = GetInputAssignmentsExcludingEN(builder, noErrors, lList, bJustInOut: true);
				foreach (IAssignmentExpression item2 in inputAssignmentsExcludingEN3)
				{
					string stInOutAssignment = ((item2 != null) ? ((IExprement)item2).ToString() : null);
					if (!string.IsNullOrEmpty(stInOutAssignment))
					{
						inputAssignmentsExcludingEN2.RemoveAll((IAssignmentExpression p) => ((IExprement)p).ToString().Equals(stInOutAssignment, StringComparison.InvariantCultureIgnoreCase));
					}
				}
				val6 = ((ICFCLanguageModelBuilder6)builder).CreateCallStatement((IExpression)null, false, Instance, inputAssignmentsExcludingEN2, outputAssignmentsExcludingENO3, true, inputAssignmentsExcludingEN3);
			}
			else
			{
				val6 = builder.CreateCallStatement((IExpression)null, false, Instance, inputAssignmentsExcludingEN2, outputAssignmentsExcludingENO3);
			}
			val2.AddStatement(val6);
			IStatement val7 = builder.CreateTypeAssertionStatement(Instance, Name, false);
			val2.AddStatement(val7);
			return (IStatement)(object)val2;
		}
		case 5:
		{
			ISequenceStatement val8 = builder.CreateSequenceStatement();
			int num2 = Name.LastIndexOf('.');
			if (num2 >= 0)
			{
				Name.Substring(0, num2);
				string text3 = Name.Substring(num2 + 1);
				if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) || Common.AvoidImprovedParameterInitialization(OwnerObject))
				{
					for (int j = 0; j < Parameters.Count; j++)
					{
						ICFCParameter parameter2 = GetParameter(j);
						if (parameter2.Value != null && parameter2.Value.Trim().Length > 0)
						{
							IExpression val9 = builder.CreateCompoAccessExpression(Instance, parameter2.Identifier);
							IExpression val10 = builder.CreateExpression(parameter2.Value);
							IStatement val11 = builder.CreateAssignmentStatement(val9, val10, (SetResetRef)0, false);
							val8.AddStatement(val11);
						}
					}
				}
				List<IAssignmentExpression> inputAssignmentsExcludingEN4 = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
				List<IOutputAssignmentExpression> outputAssignmentsExcludingENO4 = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
				IStatement val12 = builder.CreateCallStatement((IExpression)null, false, Instance + "." + text3, inputAssignmentsExcludingEN4, outputAssignmentsExcludingENO4);
				val8.AddStatement(val12);
				IStatement val13 = builder.CreateTypeAssertionStatement(Instance, Name, true);
				val8.AddStatement(val13);
				return (IStatement)(object)val8;
			}
			if (!noErrors)
			{
				return builder.CreateErrorStatement(Strings.InvalidActionIdentifier, new object[1] { Name });
			}
			break;
		}
		case 6:
			return builder.CreateCallStatement((IExpression)null, false, Name, (List<IAssignmentExpression>)null, (List<IOutputAssignmentExpression>)null);
		case 3:
		{
			List<IOutputAssignmentExpression> outputAssignmentsExcludingENO5 = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
			List<IExpression> list3 = null;
			List<IAssignmentExpression> list4 = null;
			if (flag)
			{
				list3 = GetInputExpressionsExcludingEN(builder, noErrors, lList, bContainsExtensibleInputs: true);
			}
			else
			{
				list4 = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
			}
			if (lList == null || lList.Count == 0)
			{
				int mainOutputIndex2 = GetMainOutputIndex();
				if (flag)
				{
					if (mainOutputIndex2 == -1)
					{
						return ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement((IExpression)null, false, Name, (IList<IExpression>)list3, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO5);
					}
					int num3 = (EnEno ? 1 : 0);
					if (mainOutputIndex2 >= 0)
					{
						num3 = mainOutputIndex2;
					}
					if (num3 < Outputs.Count)
					{
						builder.CurrentItem = (ICFCItem)(object)GetOutputCFCText(num3);
						IExpression expression3 = GetExpression(builder, num3);
						bool negated3 = GetOutput(num3).Negated;
						builder.CurrentItem = (ICFCItem)(object)this;
						return ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement(expression3, negated3, Name, (IList<IExpression>)list3, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO5);
					}
				}
				else
				{
					if (mainOutputIndex2 == -1)
					{
						return builder.CreateCallStatement((IExpression)null, false, Name, list4, outputAssignmentsExcludingENO5);
					}
					int num4 = (EnEno ? 1 : 0);
					if (mainOutputIndex2 >= 0)
					{
						num4 = mainOutputIndex2;
					}
					if (num4 < Outputs.Count)
					{
						builder.CurrentItem = (ICFCItem)(object)GetOutputCFCText(num4);
						IExpression expression4 = GetExpression(builder, num4);
						bool negated4 = GetOutput(num4).Negated;
						builder.CurrentItem = (ICFCItem)(object)this;
						return builder.CreateCallStatement(expression4, negated4, Name, list4, outputAssignmentsExcludingENO5);
					}
				}
				break;
			}
			ISequenceStatement val14 = builder.CreateSequenceStatement();
			{
				foreach (IStatement item3 in lList)
				{
					val14.AddStatement(item3);
				}
				return (IStatement)(object)val14;
			}
		}
		case 7:
		{
			int num5 = Name.LastIndexOf('.');
			if (num5 >= 0)
			{
				Name.Substring(0, num5);
				string text4 = Name.Substring(num5 + 1);
				List<IExpression> list5 = null;
				List<IAssignmentExpression> list6 = null;
				List<IOutputAssignmentExpression> outputAssignmentsExcludingENO6 = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
				if (flag)
				{
					list5 = GetInputExpressionsExcludingEN(builder, noErrors, lList, bContainsExtensibleInputs: true);
				}
				else
				{
					list6 = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
				}
				if (lList == null || lList.Count == 0)
				{
					ISequenceStatement val15 = builder.CreateSequenceStatement();
					int mainOutputIndex3 = GetMainOutputIndex();
					if (flag)
					{
						if (mainOutputIndex3 == -1)
						{
							IStatement val16 = ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement((IExpression)null, false, Instance + "." + text4, (IList<IExpression>)list5, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO6);
							val15.AddStatement(val16);
						}
						else
						{
							int num6 = (EnEno ? 1 : 0);
							if (mainOutputIndex3 >= 0)
							{
								num6 = mainOutputIndex3;
							}
							if (num6 < Outputs.Count)
							{
								IExpression expression5 = GetExpression(builder, num6);
								bool negated5 = GetOutput(num6).Negated;
								IStatement val17 = ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement(expression5, negated5, Instance + "." + text4, (IList<IExpression>)list5, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO6);
								val15.AddStatement(val17);
							}
						}
					}
					else if (mainOutputIndex3 == -1)
					{
						IStatement val18 = builder.CreateCallStatement((IExpression)null, false, Instance + "." + text4, list6, outputAssignmentsExcludingENO6);
						val15.AddStatement(val18);
					}
					else
					{
						int num7 = (EnEno ? 1 : 0);
						if (mainOutputIndex3 >= 0)
						{
							num7 = mainOutputIndex3;
						}
						if (num7 < Outputs.Count)
						{
							IExpression expression6 = GetExpression(builder, num7);
							bool negated6 = GetOutput(num7).Negated;
							IStatement val19 = builder.CreateCallStatement(expression6, negated6, Instance + "." + text4, list6, outputAssignmentsExcludingENO6);
							val15.AddStatement(val19);
						}
					}
					IStatement val20 = builder.CreateTypeAssertionStatement(Instance, Name, true);
					val15.AddStatement(val20);
					return (IStatement)(object)val15;
				}
				ISequenceStatement val21 = builder.CreateSequenceStatement();
				{
					foreach (IStatement item4 in lList)
					{
						val21.AddStatement(item4);
					}
					return (IStatement)(object)val21;
				}
			}
			if (!noErrors)
			{
				return builder.CreateErrorStatement(Strings.InvalidMethodIdentifier, new object[1] { Name });
			}
			break;
		}
		case 0:
			return (IStatement)(object)builder.ParseSTSnippet(base.PositionPragma + GetCall(noErrors));
		case 8:
		{
			List<IExpression> list = null;
			List<IAssignmentExpression> list2 = null;
			List<IOutputAssignmentExpression> outputAssignmentsExcludingENO = GetOutputAssignmentsExcludingENO(builder, noErrors, lList);
			if (flag)
			{
				list = GetInputExpressionsExcludingEN(builder, noErrors, lList, bContainsExtensibleInputs: true);
			}
			else
			{
				list2 = GetInputAssignmentsExcludingEN(builder, noErrors, lList);
			}
			if (lList == null || lList.Count == 0)
			{
				int num = (EnEno ? 1 : 0);
				int mainOutputIndex = GetMainOutputIndex();
				if (mainOutputIndex >= 0)
				{
					num = mainOutputIndex;
				}
				bool flag2 = !string.IsNullOrEmpty(Instance.Trim());
				if (flag)
				{
					if (num < Outputs.Count)
					{
						string text = ((!flag2) ? Name : (Instance + "." + Name));
						if (mainOutputIndex < 0)
						{
							return ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement((IExpression)null, false, text, (IList<IExpression>)list, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO);
						}
						builder.CurrentItem = (ICFCItem)(object)GetOutputCFCText(num);
						IExpression expression = GetExpression(builder, num);
						bool negated = GetOutput(num).Negated;
						builder.CurrentItem = (ICFCItem)(object)this;
						return ((ICFCLanguageModelBuilder5)((builder is ICFCLanguageModelBuilder5) ? builder : null)).CreateNonFormalCallStatement(expression, negated, text, (IList<IExpression>)list, (IList<IOutputAssignmentExpression>)outputAssignmentsExcludingENO);
					}
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0))
					{
						return builder.CreateCallStatement((IExpression)null, false, Name, (List<IAssignmentExpression>)null, (List<IOutputAssignmentExpression>)null);
					}
					break;
				}
				if (num < Outputs.Count)
				{
					string text2 = ((!flag2) ? Name : (Instance + "." + Name));
					if (mainOutputIndex < 0)
					{
						return builder.CreateCallStatement((IExpression)null, false, text2, list2, outputAssignmentsExcludingENO);
					}
					builder.CurrentItem = (ICFCItem)(object)GetOutputCFCText(num);
					IExpression expression2 = GetExpression(builder, num);
					bool negated2 = GetOutput(num).Negated;
					builder.CurrentItem = (ICFCItem)(object)this;
					return builder.CreateCallStatement(expression2, negated2, text2, list2, outputAssignmentsExcludingENO);
				}
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0))
				{
					return builder.CreateCallStatement((IExpression)null, false, Name, (List<IAssignmentExpression>)null, (List<IOutputAssignmentExpression>)null);
				}
				break;
			}
			ISequenceStatement val = builder.CreateSequenceStatement();
			{
				foreach (IStatement item5 in lList)
				{
					val.AddStatement(item5);
				}
				return (IStatement)(object)val;
			}
		}
		case 9:
			return builder.CreateCallStatement((IExpression)null, false, Name, (List<IAssignmentExpression>)null, (List<IOutputAssignmentExpression>)null);
		default:
			return builder.CreateErrorStatement(Strings.UnknownKindOfCall, new object[1] { Name });
		}
		return (IStatement)(object)builder.CreateSequenceStatement();
	}

	private List<IAssignmentExpression> GetInputAssignmentsExcludingEN(ICFCLanguageModelBuilder builder, bool noErrors, LList<IStatement> errorList, bool bJustInOut = false)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Expected I4, but got Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Invalid comparison between Unknown and I4
		//IL_0145: Unknown result type (might be due to invalid IL or missing references)
		//IL_014b: Invalid comparison between Unknown and I4
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		//IL_0199: Unknown result type (might be due to invalid IL or missing references)
		List<IAssignmentExpression> list = new List<IAssignmentExpression>();
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 2)
		{
		case 0:
		case 1:
		case 3:
		case 4:
		{
			for (int i = (EnEno ? 1 : 0); i < Inputs.Count; i++)
			{
				ICFCItem obj = Inputs[i];
				ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
				if (bJustInOut && val != null && (int)val.Direction != 2)
				{
					continue;
				}
				ICFCConnection inputConnection = GetInputConnection(i);
				IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
				if (expressionForItem != null)
				{
					IExpression val2 = null;
					val2 = ((!(builder is ICFCLanguageModelBuilder3) || !APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0)) ? builder.CreateVariableExpression(GetInputText(i)) : ((ICFCLanguageModelBuilder3)builder).CreateVariableExpression(GetInputCFCText(i)));
					IExpression val3 = expressionForItem;
					if (GetInput(i).Negated)
					{
						val3 = (IExpression)(object)builder.CreateNegatedExpression(val3);
					}
					IAssignmentExpression item2 = builder.CreateAssignmentExpression(val2, val3, false);
					list.Add(item2);
				}
			}
			break;
		}
		case 2:
		case 6:
		{
			for (int j = (EnEno ? 1 : 0); j < Inputs.Count; j++)
			{
				ICFCItem obj2 = Inputs[j];
				ICFCPin val4 = (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null);
				if (bJustInOut && val4 != null && (int)val4.Direction != 2)
				{
					continue;
				}
				ICFCConnection inputConnection2 = GetInputConnection(j);
				IExpression val5 = builder.GetExpressionForItem((ICFCItem)(object)inputConnection2, 0);
				if (noErrors && val5 == null)
				{
					val5 = builder.CreateVariableExpression("ExpressionExpectedAtTheOutputOfTheBox");
				}
				if (val5 != null)
				{
					IExpression val6 = null;
					val6 = ((!(builder is ICFCLanguageModelBuilder3) || !APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0)) ? builder.CreateVariableExpression(GetInputText(j)) : ((ICFCLanguageModelBuilder3)builder).CreateVariableExpression(GetInputCFCText(j)));
					IExpression val7 = val5;
					if (GetInput(j).Negated)
					{
						val7 = (IExpression)(object)builder.CreateNegatedExpression(val7);
					}
					IAssignmentExpression item3 = builder.CreateAssignmentExpression(val6, val7, false);
					list.Add(item3);
				}
				else
				{
					IStatement item4 = builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheBox, new object[2]
					{
						GetInputText(j),
						Name
					});
					errorList.Add(item4);
				}
			}
			break;
		}
		case 7:
		{
			string text = Instance.Trim();
			if (!string.IsNullOrEmpty(text) && text.ToUpperInvariant() != "SUPER^" && text.ToUpperInvariant() != "THIS^")
			{
				IStatement item = builder.CreateErrorStatement(Strings.SuperOrThisExpected, new object[0]);
				errorList.Add(item);
			}
			goto case 2;
		}
		}
		return list;
	}

	private List<IExpression> GetInputExpressionsExcludingEN(ICFCLanguageModelBuilder builder, bool noErrors, LList<IStatement> errorList, bool bContainsExtensibleInputs)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Expected I4, but got Unknown
		List<IExpression> list = new List<IExpression>();
		KindOfCall kindOfCall = KindOfCall;
		switch (kindOfCall - 2)
		{
		case 0:
		case 1:
		case 3:
		case 4:
		{
			for (int i = (EnEno ? 1 : 0); i < Inputs.Count; i++)
			{
				ICFCConnection inputConnection = GetInputConnection(i);
				IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
				if (expressionForItem != null)
				{
					list.Add(expressionForItem);
				}
			}
			break;
		}
		case 2:
		case 6:
		{
			for (int j = (EnEno ? 1 : 0); j < Inputs.Count; j++)
			{
				ICFCConnection inputConnection2 = GetInputConnection(j);
				IExpression val = builder.GetExpressionForItem((ICFCItem)(object)inputConnection2, 0);
				if (noErrors && val == null)
				{
					val = builder.CreateVariableExpression("ExpressionExpectedAtTheOutputOfTheBox");
				}
				bool flag = IsExtensibleInput(j);
				if (val != null)
				{
					list.Add(val);
				}
				else if (!flag)
				{
					IStatement item2 = builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheBox, new object[2]
					{
						GetInputText(j),
						Name
					});
					errorList.Add(item2);
				}
			}
			break;
		}
		case 7:
		{
			string text = Instance.Trim();
			if (!string.IsNullOrEmpty(text) && text.ToUpperInvariant() != "SUPER^" && text.ToUpperInvariant() != "THIS^")
			{
				IStatement item = builder.CreateErrorStatement(Strings.SuperOrThisExpected, new object[0]);
				errorList.Add(item);
			}
			goto case 2;
		}
		}
		return list;
	}

	private bool IsExtensibleInput(int i)
	{
		ICFCItem obj = Inputs[i];
		ICFCExtensiblePin val = (ICFCExtensiblePin)(object)((obj is ICFCExtensiblePin) ? obj : null);
		if (val != null && val.IsExtensiblePin)
		{
			return true;
		}
		return false;
	}

	private List<IOutputAssignmentExpression> GetOutputAssignmentsExcludingENO(ICFCLanguageModelBuilder builder, bool noErrors, LList<IStatement> errorList)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Invalid comparison between Unknown and I4
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		List<IOutputAssignmentExpression> list = new List<IOutputAssignmentExpression>();
		KindOfCall kindOfCall = KindOfCall;
		if ((int)kindOfCall == 4 || (int)kindOfCall == 8 || (int)kindOfCall == 9)
		{
			int mainOutputIndex = GetMainOutputIndex();
			for (int i = (EnEno ? 1 : 0); i < Outputs.Count; i++)
			{
				if (i != mainOutputIndex)
				{
					IExpression val = null;
					val = ((!(builder is ICFCLanguageModelBuilder3) || !APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0)) ? builder.CreateVariableExpression(GetOutputText(i)) : ((ICFCLanguageModelBuilder3)builder).CreateVariableExpression(GetOutputCFCText(i)));
					IExpression expression = GetExpression(builder, i);
					IAssignmentExpression val2 = builder.CreateAssignmentExpression(val, expression, true);
					IOutputAssignmentExpression item = builder.CreateOutputAssignmentExpression(val2, GetOutput(i).Negated);
					list.Add(item);
				}
			}
		}
		return list;
	}

	private int GetMainOutputIndex()
	{
		for (int i = (EnEno ? 1 : 0); i < Outputs.Count; i++)
		{
			if (GetOutputText(i) == Name)
			{
				return i;
			}
		}
		return -1;
	}

	private string AssertNameInstanceMatch(bool bQualifiedActionName)
	{
		string arg;
		if (bQualifiedActionName)
		{
			int num = Name.LastIndexOf('.');
			arg = ((num < 0) ? Name : Name.Substring(0, num));
		}
		else
		{
			arg = Name;
		}
		string arg2 = string.Format(Strings.NotAnInstanceOf, Instance, arg);
		return $"{{assert(hastype(variable:{Instance}, {arg}), '{arg2}')}}";
	}

	private IStatement CreateNameInstanceMatchStatement(ILanguageModelBuilder3 builder, bool qualifiedActionName)
	{
		string arg;
		if (qualifiedActionName)
		{
			int num = Name.LastIndexOf('.');
			arg = ((num < 0) ? Name : Name.Substring(0, num));
		}
		else
		{
			arg = Name;
		}
		string arg2 = string.Format(Strings.NotAnInstanceOf, Instance, arg);
		string text = $"assert(hastype(variable:{Instance}, {arg}), '{arg2}')";
		return builder.CreatePragmaStatement2(CreateExprementPosition((ILanguageModelBuilder)(object)builder), text);
	}

	private string GetImplicitVariable(int nIndex, bool bDecl)
	{
		ICFCPin output = GetOutput(nIndex);
		Debug.Assert(output != null);
		return Common.GetImplicitVariable(((IEmbeddedObject)base.Object).OwnerObject, ((ICFCItem)output).Id, bDecl);
	}

	public override object GetSerializableValue(string stValueName, IArchiveVersionInfo info, IArchiveReporter reporter)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Invalid comparison between Unknown and I4
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Invalid comparison between Unknown and I4
		if (stValueName == "KindOfCall")
		{
			if (info.GetTargetVersion((object)this) < Common.V3_4_1_0)
			{
				if ((int)_kindOfCall == 10)
				{
					return (object)(KindOfCall)1;
				}
				if ((int)_kindOfCall == 9)
				{
					return (object)(KindOfCall)8;
				}
			}
			return ((GenericObject2)this).GetSerializableValue(stValueName, info, reporter);
		}
		return ((GenericObject2)this).GetSerializableValue(stValueName, info, reporter);
	}

	public override ISequenceStatement GetStructuredParameterInitializationDeclaration(ICFCLanguageModelBuilder4 builder)
	{
		ISequenceStatement val = null;
		if (builder == null)
		{
			return val;
		}
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0) && base.UsesParameterInitialization)
		{
			object owner = base.OwningList.Owner;
			IObject ownerObject = ((IEmbeddedObject)((owner is ICFCImplementationObject) ? owner : null)).OwnerObject;
			Debug.Assert(ownerObject != null);
			if (Common.AvoidImprovedParameterInitialization(ownerObject))
			{
				return null;
			}
			val = ((ICFCLanguageModelBuilder)builder).CreateSequenceStatement();
			IStatement val2 = builder.CreateParameterInitializationStatement(string.Format(Common.ST_PARAMETERVARIABLE, ownerObject.MetaObject.Name), Common.ST_PARAMETERMETHODRETURNTYPE, string.Format(Common.ST_PARAMETERMETHODNAME, ownerObject.MetaObject.Name));
			val.AddStatement(val2);
		}
		return val;
	}
}
