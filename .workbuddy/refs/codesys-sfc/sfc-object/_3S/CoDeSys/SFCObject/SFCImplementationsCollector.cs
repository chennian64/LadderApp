#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCImplementationsCollector : ISFCElementVisitor
{
	private LStringBuilder _sbErrors = new LStringBuilder();

	private LStringBuilder _sbEntryActions = new LStringBuilder();

	private LStringBuilder _sbExitActions = new LStringBuilder();

	private LStringBuilder _sbMainActions = new LStringBuilder();

	private LStringBuilder _sbInitACB = new LStringBuilder();

	private LStringBuilder _sbInitStep = new LStringBuilder();

	private LStringBuilder _sbPostActions = new LStringBuilder();

	private LStringBuilder _sbIecActions = new LStringBuilder();

	private LStringBuilder _sbActionDeactivate = new LStringBuilder();

	private LStringBuilder _sbActionActivate = new LStringBuilder();

	private LStringBuilder _sbTransitionAssignment = new LStringBuilder();

	private LStringBuilder _sbStepTransition = new LStringBuilder();

	private LStringBuilder _sbBranchReset = new LStringBuilder();

	private LStringBuilder _sbInitFlagCode = new LStringBuilder();

	private LStringBuilder _sbPauseFlagCode = new LStringBuilder();

	private LStringBuilder _sbInitResetFlag = new LStringBuilder();

	private LStringBuilder _sbPauseFlag = new LStringBuilder();

	private LStringBuilder _sbTransFlag = new LStringBuilder();

	private LStringBuilder _sbCallLocalActionsToInit = new LStringBuilder();

	private LDictionaryCI<ISFCActionAssociation> _actions = new LDictionaryCI<ISFCActionAssociation>();

	private LDictionaryCI<IList> _branchLabels;

	private string _stNamespace;

	private string _stPOU;

	private SFCProperty _property;

	private SFCGeneratorSegment _sfcGenerator;

	private SFCGeneratorContainer _currentContainer;

	private ISFCSegmentElement _nextElement;

	private LList<SFCGeneratorTrans> _currentTrans = new LList<SFCGeneratorTrans>();

	private LList<SFCGeneratorStep> _currentSteps = new LList<SFCGeneratorStep>();

	private string _stCurrentStep;

	private bool _bClosed;

	private IMetaObjectStub _most;

	private IObject _owner;

	private LList<string> _localSFCActions = new LList<string>();

	public string Implementations
	{
		get
		{
			if (!_bClosed)
			{
				GeneratePendingElements();
			}
			_bClosed = true;
			LStringBuilder lStringBuilder = new LStringBuilder();
			lStringBuilder.Append("{implicit on}\r\n");
			lStringBuilder.Append(_sbErrors);
			lStringBuilder.Append(_sbInitACB);
			if (FlagUsed((Flags)10))
			{
				lStringBuilder.AppendFormat("\t__SFCTipEdge := SFCTip AND NOT __SFCTipSave;\r\n");
				lStringBuilder.AppendFormat("\t__SFCTipSave := SFCTip;\r\n");
			}
			lStringBuilder.Append(_sbInitResetFlag);
			lStringBuilder.Append(_sbPauseFlag);
			lStringBuilder.Append(_sbTransFlag);
			lStringBuilder.Append(_sbExitActions);
			lStringBuilder.Append(_sbEntryActions);
			lStringBuilder.Append(_sbInitStep);
			lStringBuilder.Append(_sbMainActions);
			lStringBuilder.Append(_sbPostActions);
			lStringBuilder.Append(_sbIecActions);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20))
			{
				LList<ISFCActionAssociation> lList = new LList<ISFCActionAssociation>(_actions.Values);
				lList.Sort(ActionComparer.Default);
				foreach (ISFCActionAssociation item in lList)
				{
					GenerateActionActivation(item);
					GenerateActionDeactivation(item);
				}
			}
			lStringBuilder.Append(_sbActionDeactivate);
			lStringBuilder.Append(_sbActionActivate);
			lStringBuilder.Append(_sbTransitionAssignment);
			lStringBuilder.Append(_sbStepTransition);
			lStringBuilder.Append("{implicit off}\r\n");
			return lStringBuilder.ToString();
		}
	}

	private bool CalcActiveTransOnly => _property.CalcActiveTransOnly;

	public SFCImplementationsCollector(LDictionaryCI<IList> branchLabels, string stNamespace, string stPOU, SFCProperty property, IMetaObjectStub most, IObject owner)
	{
		_most = most;
		_branchLabels = branchLabels;
		_stNamespace = stNamespace;
		_stPOU = stPOU;
		_property = property;
		_owner = owner;
		_sfcGenerator = new SFCGeneratorSegment();
		_currentContainer = _sfcGenerator;
		AddFlagMessages(_sbErrors, (Flags)1);
		AddFlagMessages(_sbErrors, (Flags)2);
		AddFlagMessages(_sbErrors, (Flags)5);
		AddFlagMessages(_sbErrors, (Flags)0);
		AddFlagMessages(_sbErrors, (Flags)4);
		AddFlagMessages(_sbErrors, (Flags)3);
		AddFlagMessages(_sbErrors, (Flags)6);
		AddFlagMessages(_sbErrors, (Flags)10);
		AddFlagMessages(_sbErrors, (Flags)11);
		AddFlagMessages(_sbErrors, (Flags)7);
		AddFlagMessages(_sbErrors, (Flags)8);
		AddFlagMessages(_sbErrors, (Flags)9);
		if (Common.UseAnalyzationFeature)
		{
			AddFlagMessages(_sbErrors, (Flags)13);
			AddFlagMessages(_sbErrors, (Flags)14);
		}
		if (_owner == null)
		{
			return;
		}
		int projectHandle = _owner.MetaObject.ProjectHandle;
		_ = _owner.MetaObject.ObjectGuid;
		Guid[] array = null;
		if (typeof(IActionObject).IsAssignableFrom(((object)_owner).GetType()))
		{
			array = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, _owner.MetaObject.ParentObjectGuid).SubObjectGuids;
		}
		else if (typeof(IPOUObject).IsAssignableFrom(((object)_owner).GetType()))
		{
			array = _owner.MetaObject.SubObjectGuids;
		}
		if (array == null)
		{
			return;
		}
		SortedDictionary<string, Guid> sortedDictionary = new SortedDictionary<string, Guid>();
		Guid[] array2 = array;
		foreach (Guid guid in array2)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, guid);
			Debug.Assert(metaObjectStub != null);
			sortedDictionary[metaObjectStub.Name] = guid;
		}
		foreach (Guid value in sortedDictionary.Values)
		{
			IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, value);
			Debug.Assert(metaObjectStub2 != null);
			if (typeof(IActionObject).IsAssignableFrom(metaObjectStub2.ObjectType))
			{
				Type[] embeddedObjectTypes = metaObjectStub2.EmbeddedObjectTypes;
				if (embeddedObjectTypes != null && embeddedObjectTypes.Length == 1 && typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]))
				{
					_localSFCActions.Add(metaObjectStub2.Name);
				}
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		SFCGeneratorContainer currentContainer = _currentContainer;
		SFCGeneratorContainer sFCGeneratorContainer = new SFCGeneratorBranch(!sfcbranch.Parallel);
		_currentContainer.Add(sFCGeneratorContainer);
		_currentContainer = sFCGeneratorContainer;
		LList<SFCGeneratorStep> currentSteps = _currentSteps;
		_currentSteps = new LList<SFCGeneratorStep>();
		LList<SFCGeneratorTrans> currentTrans = _currentTrans;
		_currentTrans = new LList<SFCGeneratorTrans>();
		if (sfcbranch.Parallel)
		{
			for (int i = 0; i < sfcbranch.SegmentCount; i++)
			{
				_currentTrans.Clear();
				_currentTrans.AddRange(currentTrans);
				((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
				if (_currentSteps.Count > 0)
				{
					currentSteps.AddRange(_currentSteps);
				}
				_currentSteps.Clear();
			}
			_currentTrans.Clear();
			_currentSteps = currentSteps;
		}
		else
		{
			for (int j = 0; j < sfcbranch.SegmentCount; j++)
			{
				_currentSteps.Clear();
				_currentSteps.AddRange(currentSteps);
				((ISFCElement)sfcbranch.GetSegment(j)).Accept((ISFCElementVisitor)(object)this);
				if (_currentTrans.Count > 0)
				{
					currentTrans.AddRange(_currentTrans);
				}
				_currentTrans.Clear();
			}
			_currentTrans = currentTrans;
			_currentSteps.Clear();
		}
		_currentContainer = currentContainer;
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		string variableName = ((ISFCElement)sfctrans).VariableName;
		SFCGeneratorTrans sFCGeneratorTrans = new SFCGeneratorTrans();
		_currentContainer.Add(sFCGeneratorTrans);
		_currentTrans.Add(sFCGeneratorTrans);
		foreach (SFCGeneratorStep currentStep in _currentSteps)
		{
			sFCGeneratorTrans.AddPredecessor(currentStep);
		}
		sFCGeneratorTrans.TransitionCondition = GenerateTransCondition(variableName);
		if (CalcActiveTransOnly)
		{
			string text = variableName + SFCDeclarationsCollector.TRANSITION_TMPVAR_POSTFIX;
			_sbTransitionAssignment.AppendFormat("\t{0} := {1};\r\n", text, sFCGeneratorTrans.StepCondition);
			_sbTransitionAssignment.AppendFormat("IF {0} THEN\r\n", text);
			_sbTransitionAssignment.AppendFormat("\t{0}{1} := {2}{3};\r\n", Common.GetPositionPragma(((ISFCItem)sfctrans).Id), variableName, Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfctrans).Name).Id), ((ISFCElement)sfctrans).Name.Value.Value);
			_sbTransitionAssignment.AppendFormat("END_IF\r\n");
			sFCGeneratorTrans.TransVarTmp = text;
		}
		else
		{
			_sbTransitionAssignment.AppendFormat("{0}{1} := {2}{3};\r\n", Common.GetPositionPragma(((ISFCItem)sfctrans).Id), variableName, Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfctrans).Name).Id), ((ISFCElement)sfctrans).Name.Value.Value);
			sFCGeneratorTrans.TransVarTmp = null;
		}
		_currentSteps.Clear();
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		SFCGeneratorContainer currentContainer = _currentContainer;
		SFCGeneratorContainer sFCGeneratorContainer = new SFCGeneratorSegment();
		_currentContainer.Add(sFCGeneratorContainer);
		_currentContainer = sFCGeneratorContainer;
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			if (i < sfcsegment.ElementCount - 1)
			{
				_nextElement = sfcsegment.GetElement(i + 1);
			}
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
			_nextElement = null;
		}
		_currentContainer = currentContainer;
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		_stCurrentStep = ((ISFCElement)sfcstep).VariableName;
		string variableType = ((ISFCElement)sfcstep).GetVariableType(_stNamespace);
		_sbErrors.AppendFormat("{{IF NOT hastype(variable:{0}, {1})}}\r\n\t", _stCurrentStep, variableType);
		_sbErrors.Append(Common.GetCompileErrorPragma("Error.ImpVarHasWrongType", ((ISFCItem)sfcstep).Id, _stCurrentStep, variableType));
		_sbErrors.AppendFormat("\t;\r\n{{END_IF}}\r\n");
		_sbInitStep.Append(Common.GetPositionPragma(((ISFCItem)sfcstep).Id));
		_sbInitStep.AppendFormat("\r\nIF {0}._x THEN\r\n", _stCurrentStep);
		_sbInitStep.AppendFormat("\t{0}.t := TIME() - {0}._t;\r\n", _stCurrentStep);
		string value = sfcstep.MaxTime.Value.Value;
		value = (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)10) ? (string.IsNullOrEmpty(value) ? string.Empty : value.Trim()) : ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)60)) ? Common.GetToken(sfcstep.MaxTime) : Common.GetExpressionText(sfcstep.MaxTime.Value.Value)));
		if (value.Length > 0)
		{
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)10))
			{
				value = $"{Common.GetPositionPragma(((ISFCItem)sfcstep.MaxTime).Id)}({value})";
			}
			if (FlagUsed((Flags)5))
			{
				if (FlagUsed((Flags)0))
				{
					_sbInitStep.AppendFormat("\tIF SFCEnableLimit AND {0}.t >= {1} THEN\r\n", _stCurrentStep, value);
					if (FlagUsed((Flags)11))
					{
						_sbInitStep.AppendFormat("\t\tIF NOT SFCTipMode THEN\r\n");
						_sbInitStep.AppendFormat("\t\t\tSFCError := TRUE;\r\n");
						if (FlagUsed((Flags)7))
						{
							_sbInitStep.AppendFormat("\t\t\tSFCErrorStep := '{0}';\r\n", Common.GetIdentifier(((ISFCElement)sfcstep).Name));
						}
						if (FlagUsed((Flags)8))
						{
							_sbInitStep.AppendFormat("\t\t\tSFCErrorPOU := '{0}';\r\n", Common.GetIdentifier(_stPOU));
						}
						if (Common.UseAnalyzationFeature)
						{
							if (FlagUsed((Flags)13))
							{
								if (_nextElement is ISFCTransition)
								{
									ISFCSegmentElement nextElement = _nextElement;
									ISFCTransition val = (ISFCTransition)(object)((nextElement is ISFCTransition) ? nextElement : null);
									GetElementExpression((ISFCElement)(object)val);
									_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpression(InputExp := {0}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n", ((ISFCElement)val).Name.Value.Value);
								}
								else if (_nextElement is ISFCBranch)
								{
									ISFCSegmentElement nextElement2 = _nextElement;
									ISFCBranch val2 = (ISFCBranch)(object)((nextElement2 is ISFCBranch) ? nextElement2 : null);
									if (!val2.Parallel)
									{
										string text = null;
										for (int i = 0; i < val2.SegmentCount; i++)
										{
											ISFCSegment segment = val2.GetSegment(i);
											if (segment.ElementCount > 0)
											{
												ISFCElement element = (ISFCElement)(object)segment.GetElement(0);
												if (element is ISFCTransition)
												{
													ISFCTransition val3 = (ISFCTransition)(object)((element is ISFCTransition) ? element : null);
													text = ((text != null) ? ("(" + text + ") AND (" + ((ISFCElement)val3).Name.Value.Value + ")") : ((ISFCElement)val3).Name.Value.Value);
												}
											}
										}
										_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpression(InputExp := {0}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n", text);
									}
								}
							}
							if (FlagUsed((Flags)14))
							{
								if (_nextElement is ISFCTransition)
								{
									ISFCSegmentElement nextElement3 = _nextElement;
									ISFCTransition val4 = (ISFCTransition)(object)((nextElement3 is ISFCTransition) ? nextElement3 : null);
									_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpressionTable(InputExp := {0}, DoAnalyze := TRUE, OutTable => SFCErrorAnalyzationTable);\r\n", ((ISFCElement)val4).Name.Value.Value);
								}
								else if (_nextElement is ISFCBranch)
								{
									ISFCSegmentElement nextElement4 = _nextElement;
									ISFCBranch val5 = (ISFCBranch)(object)((nextElement4 is ISFCBranch) ? nextElement4 : null);
									if (!val5.Parallel)
									{
										string text2 = null;
										for (int j = 0; j < val5.SegmentCount; j++)
										{
											ISFCSegment segment2 = val5.GetSegment(j);
											if (segment2.ElementCount > 0)
											{
												ISFCElement element2 = (ISFCElement)(object)segment2.GetElement(0);
												if (element2 is ISFCTransition)
												{
													ISFCTransition val6 = (ISFCTransition)(object)((element2 is ISFCTransition) ? element2 : null);
													text2 = ((text2 != null) ? ("(" + text2 + ") AND (" + ((ISFCElement)val6).Name.Value.Value + ")") : ((ISFCElement)val6).Name.Value.Value);
												}
											}
										}
										_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpressionTable(InputExp := {0}, DoAnalyze := TRUE, OutTable => SFCErrorAnalyzationTable);\r\n", text2);
									}
								}
							}
						}
						_sbInitStep.AppendFormat("\t\tEND_IF\r\n");
					}
					else
					{
						_sbInitStep.AppendFormat("\t\tSFCError := TRUE;\r\n");
						if (FlagUsed((Flags)7))
						{
							_sbInitStep.AppendFormat("\t\tSFCErrorStep := '{0}';\r\n", Common.GetIdentifier(((ISFCElement)sfcstep).Name));
						}
						if (FlagUsed((Flags)8))
						{
							_sbInitStep.AppendFormat("\t\tSFCErrorPOU := '{0}';\r\n", Common.GetIdentifier(_stPOU));
						}
						if (Common.UseAnalyzationFeature)
						{
							if (FlagUsed((Flags)13))
							{
								if (_nextElement is ISFCTransition)
								{
									ISFCSegmentElement nextElement5 = _nextElement;
									ISFCTransition val7 = (ISFCTransition)(object)((nextElement5 is ISFCTransition) ? nextElement5 : null);
									_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpression(InputExp := {0}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n", ((ISFCElement)val7).Name.Value.Value);
								}
								else if (_nextElement is ISFCBranch)
								{
									ISFCSegmentElement nextElement6 = _nextElement;
									ISFCBranch val8 = (ISFCBranch)(object)((nextElement6 is ISFCBranch) ? nextElement6 : null);
									if (!val8.Parallel)
									{
										string text3 = null;
										for (int k = 0; k < val8.SegmentCount; k++)
										{
											ISFCSegment segment3 = val8.GetSegment(k);
											if (segment3.ElementCount > 0)
											{
												ISFCElement element3 = (ISFCElement)(object)segment3.GetElement(0);
												if (element3 is ISFCTransition)
												{
													ISFCTransition val9 = (ISFCTransition)(object)((element3 is ISFCTransition) ? element3 : null);
													text3 = ((text3 != null) ? ("(" + text3 + ") AND (" + ((ISFCElement)val9).Name.Value.Value + ")") : ((ISFCElement)val9).Name.Value.Value);
												}
											}
										}
										_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpression(InputExp := {0}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n", text3);
									}
								}
							}
							if (FlagUsed((Flags)14))
							{
								if (_nextElement is ISFCTransition)
								{
									ISFCSegmentElement nextElement7 = _nextElement;
									ISFCTransition val10 = (ISFCTransition)(object)((nextElement7 is ISFCTransition) ? nextElement7 : null);
									_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpressionTable(InputExp := {0}, DoAnalyze := TRUE, OutTable => SFCErrorAnalyzationTable);\r\n", ((ISFCElement)val10).Name.Value.Value);
								}
								else if (_nextElement is ISFCBranch)
								{
									ISFCSegmentElement nextElement8 = _nextElement;
									ISFCBranch val11 = (ISFCBranch)(object)((nextElement8 is ISFCBranch) ? nextElement8 : null);
									if (!val11.Parallel)
									{
										string text4 = null;
										for (int l = 0; l < val11.SegmentCount; l++)
										{
											ISFCSegment segment4 = val11.GetSegment(l);
											if (segment4.ElementCount > 0)
											{
												ISFCElement element4 = (ISFCElement)(object)segment4.GetElement(0);
												if (element4 is ISFCTransition)
												{
													ISFCTransition val12 = (ISFCTransition)(object)((element4 is ISFCTransition) ? element4 : null);
													text4 = ((text4 != null) ? ("(" + text4 + ") AND (" + ((ISFCElement)val12).Name.Value.Value + ")") : ((ISFCElement)val12).Name.Value.Value);
												}
											}
										}
										_sbInitStep.AppendFormat("\t\t\t__AnalyzeExpressionTable(InputExp := {0}, DoAnalyze := TRUE, OutTable => SFCErrorAnalyzationTable);\r\n", text4);
									}
								}
							}
						}
					}
					_sbInitStep.AppendFormat("\tEND_IF\r\n");
				}
				else
				{
					_sbInitStep.AppendFormat("\tIF {0}.t >= {1} THEN\r\n", _stCurrentStep, value);
					_sbInitStep.AppendFormat("\t\tSFCError := TRUE;\r\n");
					if (FlagUsed((Flags)7))
					{
						_sbInitStep.AppendFormat("\t\tSFCErrorStep := '{0}';\r\n", Common.GetIdentifier(((ISFCElement)sfcstep).Name));
					}
					if (FlagUsed((Flags)8))
					{
						_sbInitStep.AppendFormat("\t\tSFCErrorPOU := '{0}';\r\n", Common.GetIdentifier(_stPOU));
					}
					_sbInitStep.AppendFormat("\tEND_IF\r\n");
				}
			}
		}
		_sbInitStep.AppendFormat("END_IF\r\n");
		if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)10))
		{
			_sbInitStep.AppendFormat("{0}.x := {0}._x;\r\n", _stCurrentStep);
		}
		else
		{
			_sbPostActions.Append(Common.GetPositionPragma(((ISFCItem)sfcstep).Id));
			_sbPostActions.AppendFormat("{0}.x := {0}._x;\r\n", _stCurrentStep);
		}
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)2, (ushort)0) && sfcstep.InitStep && FlagUsed((Flags)9))
		{
			_sbInitFlagCode.AppendFormat("\tSFCCurrentStep := '{0}';\r\n", Common.GetIdentifier(((ISFCElement)sfcstep).Name));
		}
		_sbInitFlagCode.AppendFormat("\t{0}._x := {0}.x := {1};\r\n", _stCurrentStep, sfcstep.InitStep ? "TRUE" : "FALSE");
		if (!sfcstep.InitStep)
		{
			_sbInitFlagCode.AppendFormat("\t{0}._t := TIME();\r\n", _stCurrentStep);
			_sbPauseFlagCode.AppendFormat("\t{0}._t := TIME();\r\n", _stCurrentStep);
		}
		if (Common.GetIdentifier(sfcstep.EntryAction).Length > 0)
		{
			string identifier = Common.GetIdentifier(sfcstep.EntryAction);
			_sbEntryActions.AppendFormat("\r\nIF {0}._x AND NOT {0}.x THEN\r\n", _stCurrentStep);
			_sbEntryActions.AppendFormat("\t{0}{1}();\r\n", Common.GetPositionPragma(((ISFCItem)sfcstep.EntryAction).Id), identifier);
			_sbEntryActions.AppendFormat("END_IF\r\n");
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0))
			{
				GenerateLocalActionsReset(identifier);
			}
		}
		if (Common.GetIdentifier(sfcstep.ExitAction).Length > 0)
		{
			string identifier2 = Common.GetIdentifier(sfcstep.ExitAction);
			_sbExitActions.AppendFormat("\r\nIF NOT {0}._x AND {0}.x THEN\r\n", _stCurrentStep);
			_sbExitActions.AppendFormat("\t{0}{1}();\r\n", Common.GetPositionPragma(((ISFCItem)sfcstep.ExitAction).Id), identifier2);
			_sbExitActions.AppendFormat("END_IF\r\n");
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0))
			{
				GenerateLocalActionsReset(identifier2);
			}
		}
		if (Common.GetIdentifier(sfcstep.MainAction).Length > 0)
		{
			string identifier3 = Common.GetIdentifier(sfcstep.MainAction);
			_sbMainActions.AppendFormat("\r\nIF {0}._x THEN\r\n", _stCurrentStep);
			_sbMainActions.AppendFormat("\t{0}{1}();\r\n", Common.GetPositionPragma(((ISFCItem)sfcstep.MainAction).Id), identifier3);
			_sbMainActions.AppendFormat("END_IF\r\n");
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)8, (ushort)0))
			{
				GenerateLocalActionsReset(identifier3);
			}
		}
		SFCGeneratorStep sFCGeneratorStep = new SFCGeneratorStep();
		_currentSteps.Add(sFCGeneratorStep);
		LStringBuilder lStringBuilder = new LStringBuilder();
		if (FlagUsed((Flags)6))
		{
			lStringBuilder.AppendFormat("\tSFCTrans := TRUE;\r\n");
		}
		if (FlagUsed((Flags)9))
		{
			lStringBuilder.AppendFormat("\tSFCCurrentStep := '{0}';\r\n", Common.GetIdentifier(((ISFCElement)sfcstep).Name));
		}
		string flags = lStringBuilder.ToString();
		LStringBuilder lStringBuilder2 = new LStringBuilder();
		lStringBuilder2.AppendFormat("\t{0}._x := TRUE;\r\n", _stCurrentStep);
		lStringBuilder2.AppendFormat("\t{0}.t := t#0ms;\r\n", _stCurrentStep);
		lStringBuilder2.AppendFormat("\t{0}._t := TIME();\r\n", _stCurrentStep);
		sFCGeneratorStep.Activation = lStringBuilder2.ToString();
		foreach (SFCGeneratorTrans currentTran in _currentTrans)
		{
			currentTran.AddSuccessor(sFCGeneratorStep);
			currentTran.Flags = flags;
		}
		for (int m = 0; m < sfcstep.ActionCount; m++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(m)).Accept((ISFCElementVisitor)(object)this);
		}
		string value2 = sfcstep.MinTime.Value.Value;
		value2 = (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)10) ? (string.IsNullOrEmpty(value2) ? string.Empty : value2.Trim()) : ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)60)) ? Common.GetToken(sfcstep.MinTime) : Common.GetExpressionText(sfcstep.MinTime.Value.Value)));
		if (value2.Length > 0)
		{
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)10))
			{
				value2 = $"{Common.GetPositionPragma(((ISFCItem)sfcstep.MinTime).Id)}({value2})";
			}
			sFCGeneratorStep.Condition = "(" + _stCurrentStep + ".x AND " + _stCurrentStep + ".t >= " + value2 + ")";
		}
		else
		{
			sFCGeneratorStep.Condition = _stCurrentStep + ".x";
		}
		LStringBuilder lStringBuilder3 = new LStringBuilder();
		lStringBuilder3.AppendFormat("\t{0}._x := FALSE;\r\n", _stCurrentStep);
		lStringBuilder3.AppendFormat("\t{0}.t := t#0ms;\r\n", _stCurrentStep);
		sFCGeneratorStep.Deactivation = lStringBuilder3.ToString();
		_stCurrentStep = null;
		_currentTrans.Clear();
	}

	private static bool IsTransitionObject(IMetaObjectStub mos, string stTransitionName)
	{
		Guid[] subObjectGuids = mos.SubObjectGuids;
		foreach (Guid guid in subObjectGuids)
		{
			if (APEnvironment.ObjectMgr.GetMetaObjectStub(mos.ProjectHandle, guid).Name == stTransitionName)
			{
				return true;
			}
		}
		return false;
	}

	private string GetElementExpression(ISFCElement sfcelem)
	{
		if (sfcelem is ISFCTransition)
		{
			ISFCSegmentElement nextElement = _nextElement;
			ISFCTransition val = (ISFCTransition)(object)((nextElement is ISFCTransition) ? nextElement : null);
			_ = ((ISFCElement)val).Name.Value.Value;
			if (!IsTransitionObject(_most, ((ISFCElement)val).Name.Value.Value))
			{
				return $"__AnalyzeExpression(InputExp := {((ISFCElement)val).Name.Value.Value}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n";
			}
		}
		else if (_nextElement is ISFCBranch)
		{
			ISFCSegmentElement nextElement2 = _nextElement;
			ISFCBranch val2 = (ISFCBranch)(object)((nextElement2 is ISFCBranch) ? nextElement2 : null);
			if (!val2.Parallel)
			{
				string text = null;
				for (int i = 0; i < val2.SegmentCount; i++)
				{
					ISFCSegment segment = val2.GetSegment(i);
					if (segment.ElementCount > 0)
					{
						string elementExpression = GetElementExpression((ISFCElement)(object)segment.GetElement(0));
						if (elementExpression != null)
						{
							text = ((text != null) ? ("(" + text + ") AND (" + elementExpression + ")") : elementExpression);
						}
					}
				}
				return $"__AnalyzeExpression(InputExp := {text}, DoAnalyze := TRUE, OutString => SFCErrorAnalyzation);\r\n";
			}
		}
		return null;
	}

	private void GenerateActionDeactivation(ISFCActionAssociation sfcaa)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcaa).Name);
		string variableName = ((ISFCElement)sfcaa).VariableName;
		_sbActionDeactivate.AppendFormat("{0}.AC();\r\n", variableName);
		_sbActionDeactivate.AppendFormat("{0}._x := {0}.AC.Q;\r\n", variableName);
		_sbActionDeactivate.AppendFormat("\r\n{{IF NOT hastype(variable:{0}, BOOL)}}\r\n", identifier);
		_sbActionDeactivate.AppendFormat("\tIF {0}.x AND NOT {0}._x THEN\r\n", variableName);
		_sbActionDeactivate.AppendFormat("\t\t{0}{1}();\r\n", Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfcaa).Name).Id), identifier);
		_sbActionDeactivate.AppendFormat("\tEND_IF\r\n");
		_sbActionDeactivate.AppendFormat("{{ELSE}}\r\n");
		_sbActionDeactivate.AppendFormat("\t{0} := {1}._x;\r\n", identifier, variableName);
		_sbActionDeactivate.AppendFormat("{{END_IF}}\r\n");
	}

	private void GenerateActionActivation(ISFCActionAssociation sfcaa)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcaa).Name);
		string variableName = ((ISFCElement)sfcaa).VariableName;
		_sbActionActivate.AppendFormat("{0}.AC();\r\n", variableName);
		_sbActionActivate.AppendFormat("{0}._x := {0}.AC.Q OR ({0}._x AND {0}.AC.P);\r\n", variableName);
		_sbActionActivate.AppendFormat("{{IF NOT hastype(variable:{0}, BOOL)}}\r\n", identifier);
		_sbActionActivate.AppendFormat("\tIF {0}._x THEN\r\n", variableName);
		_sbActionActivate.AppendFormat("\t\t{0}.x := {0}._x;\r\n", variableName);
		_sbActionActivate.AppendFormat("\r\n\t\t{0}{1}();\r\n", Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfcaa).Name).Id), identifier);
		_sbActionActivate.AppendFormat("\tEND_IF\r\n");
		_sbActionActivate.AppendFormat("\t{0}.x := {0}._x;\r\n", variableName);
		_sbActionActivate.AppendFormat("{{ELSE}}\r\n");
		_sbActionActivate.AppendFormat("\t{0}.x := {0}._x;\r\n", variableName);
		_sbActionActivate.AppendFormat("\t{0} := {1}._x;\r\n", identifier, variableName);
		_sbActionActivate.AppendFormat("{{END_IF}}\r\n");
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		//IL_0349: Unknown result type (might be due to invalid IL or missing references)
		//IL_0387: Unknown result type (might be due to invalid IL or missing references)
		//IL_038e: Invalid comparison between Unknown and I4
		//IL_03ca: Unknown result type (might be due to invalid IL or missing references)
		//IL_03d1: Invalid comparison between Unknown and I4
		//IL_0392: Unknown result type (might be due to invalid IL or missing references)
		//IL_0399: Invalid comparison between Unknown and I4
		//IL_03e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_03ee: Invalid comparison between Unknown and I4
		//IL_0971: Unknown result type (might be due to invalid IL or missing references)
		//IL_0978: Invalid comparison between Unknown and I4
		//IL_03a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_03ac: Invalid comparison between Unknown and I4
		//IL_03fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0407: Invalid comparison between Unknown and I4
		//IL_03b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_03bc: Invalid comparison between Unknown and I4
		//IL_04f3: Unknown result type (might be due to invalid IL or missing references)
		//IL_050f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0516: Invalid comparison between Unknown and I4
		//IL_051d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0524: Invalid comparison between Unknown and I4
		//IL_0931: Unknown result type (might be due to invalid IL or missing references)
		//IL_0938: Invalid comparison between Unknown and I4
		//IL_0859: Unknown result type (might be due to invalid IL or missing references)
		//IL_07ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_07f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_07fe: Invalid comparison between Unknown and I4
		string identifier = Common.GetIdentifier(((ISFCElement)sfcaa).Name);
		string variableName = ((ISFCElement)sfcaa).VariableName;
		string variableType = ((ISFCElement)sfcaa).GetVariableType(_stNamespace);
		_sbErrors.AppendFormat("{{IF NOT hastype(variable:{0}, {1})}}\r\n\t", variableName, variableType);
		_sbErrors.Append(Common.GetCompileErrorPragma("Error.ImpVarHasWrongType", ((ISFCItem)sfcaa).Id, variableName, variableType));
		_sbErrors.AppendFormat("\t;\r\n{{END_IF}}\r\n");
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)3, (ushort)50))
		{
			_sbErrors.AppendFormat("{{IF defined (TTTZZZTThjgasdg)}}\r\n");
			_sbErrors.AppendFormat("\tIF FALSE THEN\r\n");
			_sbErrors.AppendFormat("\t\t{0}{1} := FALSE;\r\n", Common.GetPositionPragma(((ISFCItem)((ISFCElement)sfcaa).Name).Id), ((ISFCElement)sfcaa).Name.Value.Value);
			_sbErrors.AppendFormat("\tEND_IF\r\n");
			_sbErrors.AppendFormat("{{END_IF}}\r\n");
		}
		if (!_actions.ContainsKey(variableName))
		{
			_actions[variableName] = sfcaa;
			_sbInitACB.AppendFormat("{0}.AC.RESET();\r\n", variableName);
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20))
			{
				GenerateActionDeactivation(sfcaa);
				GenerateActionActivation(sfcaa);
			}
			_sbInitFlagCode.AppendFormat("\t\t\t{0}._x := {0}.x := FALSE;\r\n", variableName);
			_sbInitFlagCode.AppendFormat("\t\t\t{0}.AC.R0 := TRUE;\r\n", variableName);
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)3, (ushort)0, (ushort)20))
			{
				_sbInitFlagCode.AppendFormat("\t\t\t{{IF NOT hastype(variable:{0}, BOOL)}}\r\n", identifier);
				_sbInitFlagCode.AppendFormat("\t\t\t\t{0}();\r\n", identifier);
				_sbInitFlagCode.AppendFormat("\t\t\t{{ELSE}}\r\n");
				_sbInitFlagCode.AppendFormat("\t\t\t\t{0} := FALSE;\r\n", identifier);
				_sbInitFlagCode.AppendFormat("\t\t\t{{END_IF}}\r\n");
			}
			else
			{
				_sbInitFlagCode.AppendFormat("\t\t\t{0}.AC();\r\n", variableName);
				_sbInitFlagCode.AppendFormat("\t\t\t{{IF hastype(variable:{0}, BOOL)}}\r\n", identifier);
				_sbInitFlagCode.AppendFormat("\t\t\t\t{0} := FALSE;\r\n", identifier);
				_sbInitFlagCode.AppendFormat("\t\t\t{{END_IF}}\r\n");
			}
			_sbInitFlagCode.AppendFormat("\t\t\t{0}.AC.R0 := FALSE;\r\n", variableName);
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0))
			{
				GenerateLocalActionsReset(identifier);
			}
		}
		LStringBuilder lStringBuilder = (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)24) ? _sbIecActions : _sbInitStep);
		lStringBuilder.Append(Common.GetPositionPragma(((ISFCItem)sfcaa.Qualifier).Id));
		IToken val = null;
		IScanner val2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(sfcaa.Qualifier.Value.Value, false, false, false, false);
		val2.GetNext(ref val);
		string text = string.Empty;
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)20))
		{
			text = sfcaa.Qualifier.Value.Value.Substring(val2.SourceOffset);
		}
		if ((int)val.Type == 13 || ((int)val.Type == 15 && ((int)val2.GetOperator(val) == 156 || (int)val2.GetOperator(val) == 155)))
		{
			string text2 = string.Empty;
			if ((int)val.Type == 13)
			{
				text2 = val2.GetIdentifier(val);
			}
			else if ((int)val2.GetOperator(val) == 156)
			{
				text2 = "S";
			}
			else if ((int)val2.GetOperator(val) == 155)
			{
				text2 = "R";
			}
			if (string.Compare(text2, "T", StringComparison.OrdinalIgnoreCase) == 0)
			{
				lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNotDefined", ((ISFCItem)sfcaa.Qualifier).Id, text2));
				return;
			}
			string text3 = text2;
			if (string.Compare(text2, "S", StringComparison.OrdinalIgnoreCase) == 0 || string.Compare(text2, "R", StringComparison.OrdinalIgnoreCase) == 0)
			{
				text3 = text2 + "0";
			}
			lStringBuilder.AppendFormat("{{IF NOT defined(variable:{0}.AC.{1})}}\r\n\t", variableName, text3);
			lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNotDefined", ((ISFCItem)sfcaa.Qualifier).Id, text2));
			lStringBuilder.AppendFormat("{{ELSE}}\r\n");
			lStringBuilder.AppendFormat("\t{0}.AC.{1} S= {2}.x;\r\n", variableName, text3, _stCurrentStep);
			val2.GetNext(ref val);
			if (string.IsNullOrEmpty(text))
			{
				text = val2.GetTokenText(val);
			}
			if ((int)val.Type != 21)
			{
				if ((int)val.Type == 10)
				{
					lStringBuilder.AppendFormat("{{IF NOT hasattribute(variable:{0}.AC.{1}, 'TimeControlled')}}\r\n\t", variableName, text3);
					lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNotTimeControlled", ((ISFCItem)sfcaa.Qualifier).Id, text2));
					lStringBuilder.AppendFormat("{{ELSE}}\r\n");
					if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20))
					{
						lStringBuilder.AppendFormat("\t{0}.AC.T := {1};\r\n", variableName, text);
					}
					else
					{
						lStringBuilder.AppendFormat("\tIF {0}.x THEN\r\n", _stCurrentStep);
						lStringBuilder.AppendFormat("\t\t{0}.AC.T := {1};\r\n", variableName, text);
						lStringBuilder.AppendFormat("\tEND_IF\r\n");
					}
					lStringBuilder.AppendFormat("{{END_IF}}\r\n");
				}
				else
				{
					lStringBuilder.AppendFormat("{{IF hasattribute(variable:{0}.AC.{1}, 'TimeControlled')}}\r\n", variableName, text3);
					lStringBuilder.AppendFormat("\t{{IF NOT hastype(variable:{0}, TIME)}}\r\n\t\t", text);
					lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNeedsTime", ((ISFCItem)sfcaa.Qualifier).Id, text2));
					lStringBuilder.AppendFormat("\t{{ELSE}}\r\n");
					if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20))
					{
						lStringBuilder.AppendFormat("\t\t{0}.AC.T := {1};\r\n", variableName, text);
					}
					else
					{
						lStringBuilder.AppendFormat("\t\tIF {0}.x THEN\r\n", _stCurrentStep);
						lStringBuilder.AppendFormat("\t\t\t{0}.AC.T := {1};\r\n", variableName, text);
						lStringBuilder.AppendFormat("\t\tEND_IF\r\n");
					}
					lStringBuilder.AppendFormat("\t{{END_IF}}\r\n");
					lStringBuilder.AppendFormat("{{ELSE}}\r\n");
					if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20))
					{
						lStringBuilder.AppendFormat("\t{0}.AC.{1}_P := {2};\r\n", variableName, text3, text);
					}
					else
					{
						lStringBuilder.AppendFormat("\tIF {0}.x THEN\r\n", _stCurrentStep);
						lStringBuilder.AppendFormat("\t\t{0}.AC.{1}_P := {2};\r\n", variableName, text3, text);
						lStringBuilder.AppendFormat("\tEND_IF\r\n");
					}
					lStringBuilder.AppendFormat("{{END_IF}}\r\n");
				}
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)20))
				{
					IExpression val3 = null;
					IScanner val4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
					IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val4);
					IParser obj2 = ((obj is IParser2) ? obj : null);
					Debug.Assert(obj2 != null);
					val3 = ((IParser2)obj2).ParseExpression();
					val4.GetNext(ref val);
					if ((int)val.Type != 21)
					{
						lStringBuilder.Append(Common.GetErrorPragma("Error.OnlyOneParameterPerQualifierAllowed", ((ISFCItem)sfcaa.Qualifier).Id));
					}
					if (val3 == null)
					{
						lStringBuilder.Append(Common.GetErrorPragma("Error.WrongQualifierParameter", ((ISFCItem)sfcaa.Qualifier).Id, text));
					}
				}
				else
				{
					val2.GetNext(ref val);
				}
			}
			else
			{
				lStringBuilder.AppendFormat("{{IF hasattribute(variable:{0}.AC.{1}, 'TimeControlled')}}\r\n\t", variableName, text3);
				lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNeedsTime", ((ISFCItem)sfcaa.Qualifier).Id, text2));
				lStringBuilder.AppendFormat("{{ELSE}}\r\n");
				lStringBuilder.AppendFormat("\t{{IF defined(variable:{0}.AC.{1}_P)}}\r\n\t\t", variableName, text3);
				lStringBuilder.Append(Common.GetCompileErrorPragma("Error.QualifierNeedsParameter", ((ISFCItem)sfcaa.Qualifier).Id, text2));
				lStringBuilder.AppendFormat("\t{{END_IF}}\r\n");
				lStringBuilder.AppendFormat("{{END_IF}}\r\n");
			}
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)20) && (int)val.Type != 21)
			{
				lStringBuilder.Append(Common.GetErrorPragma("Error.OnlyOneParameterPerQualifierAllowed", ((ISFCItem)sfcaa.Qualifier).Id));
			}
			lStringBuilder.AppendFormat("{{END_IF}}\r\n");
		}
		else if ((int)val.Type != 21)
		{
			lStringBuilder.Append(Common.GetErrorPragma("Error.QualifierNotDefined", ((ISFCItem)sfcaa.Qualifier).Id, text));
		}
		else
		{
			lStringBuilder.Append(Common.GetErrorPragma("Error.NoQualifier", ((ISFCItem)sfcaa.Qualifier).Id, variableName));
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		string identifier = Common.GetIdentifier(((ISFCElement)sfcjump).Name);
		if (_branchLabels.ContainsKey(identifier))
		{
			foreach (string item in _branchLabels[identifier])
			{
				SFCGeneratorStep sFCGeneratorStep = new SFCGeneratorStep();
				LStringBuilder lStringBuilder = new LStringBuilder();
				if (FlagUsed((Flags)6))
				{
					lStringBuilder.AppendFormat("\tSFCTrans := TRUE;\r\n");
				}
				if (FlagUsed((Flags)9))
				{
					lStringBuilder.AppendFormat("\tSFCCurrentStep := '{0}';\r\n", item);
				}
				string flags = lStringBuilder.ToString();
				LStringBuilder lStringBuilder2 = new LStringBuilder();
				lStringBuilder2.AppendFormat("\t{0}._x := TRUE;\r\n", item);
				lStringBuilder2.AppendFormat("\t{0}.t := t#0ms;\r\n", item);
				lStringBuilder2.AppendFormat("\t{0}._t := TIME();\r\n", item);
				sFCGeneratorStep.Activation = lStringBuilder2.ToString();
				foreach (SFCGeneratorTrans currentTran in _currentTrans)
				{
					currentTran.AddSuccessor(sFCGeneratorStep);
					currentTran.Flags = flags;
				}
			}
		}
		else
		{
			SFCGeneratorStep sFCGeneratorStep2 = new SFCGeneratorStep();
			LStringBuilder lStringBuilder3 = new LStringBuilder();
			if (FlagUsed((Flags)6))
			{
				lStringBuilder3.AppendFormat("\tSFCTrans := TRUE;\r\n");
			}
			if (FlagUsed((Flags)9))
			{
				lStringBuilder3.AppendFormat("\tSFCCurrentStep := '{0}';\r\n", identifier);
			}
			string flags2 = lStringBuilder3.ToString();
			LStringBuilder lStringBuilder4 = new LStringBuilder();
			lStringBuilder4.AppendFormat("\t{0}._x := TRUE;\r\n", identifier);
			lStringBuilder4.AppendFormat("\t{0}.t := t#0ms;\r\n", identifier);
			lStringBuilder4.AppendFormat("\t{0}._t := TIME();\r\n", identifier);
			sFCGeneratorStep2.Activation = lStringBuilder4.ToString();
			foreach (SFCGeneratorTrans currentTran2 in _currentTrans)
			{
				currentTran2.AddSuccessor(sFCGeneratorStep2);
				currentTran2.Flags = flags2;
			}
		}
		_currentTrans.Clear();
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}

	private void GenerateLocalActionsReset(string stLocalAction)
	{
		if (_localSFCActions.Contains(stLocalAction))
		{
			_sbCallLocalActionsToInit.AppendFormat("\t__InitLocalActions := TRUE;\r\n");
			_sbCallLocalActionsToInit.AppendFormat("\t{0}();\r\n", stLocalAction);
		}
	}

	private string GenerateTransCondition(string stTrans)
	{
		if (FlagUsed((Flags)10))
		{
			if (FlagUsed((Flags)11))
			{
				return $"(({stTrans}) AND NOT SFCTipMode OR __SFCTipEdge)";
			}
			return $"(({stTrans}) OR __SFCTipEdge)";
		}
		return $"({stTrans})";
	}

	private void GeneratePendingElements()
	{
		_sbStepTransition = new LStringBuilder();
		_sfcGenerator.Generate(_sbStepTransition, bAlternative: false);
		if (FlagUsed((Flags)5))
		{
			_sbInitFlagCode.AppendFormat("SFCError := FALSE;\r\n");
			if (FlagUsed((Flags)7))
			{
				_sbInitFlagCode.AppendFormat("SFCErrorStep := '';\r\n");
			}
			if (FlagUsed((Flags)8))
			{
				_sbInitFlagCode.AppendFormat("SFCErrorPOU := '';\r\n");
			}
			if (Common.UseAnalyzationFeature)
			{
				if (FlagUsed((Flags)13))
				{
					_sbInitFlagCode.AppendFormat("SFCErrorAnalyzation := '';\r\n");
				}
				if (FlagUsed((Flags)14))
				{
					_sbInitFlagCode.Append("FOR __AnalyzeExpressionTable.Index := 0 TO TABLE_UPPER_BOUND DO\r\n");
					_sbInitFlagCode.Append("\tSFCErrorAnalyzationTable[__AnalyzeExpressionTable.Index].name := ''; \r\n");
					_sbInitFlagCode.Append("\tSFCErrorAnalyzationTable[__AnalyzeExpressionTable.Index].address := ''; \r\n");
					_sbInitFlagCode.Append("\tSFCErrorAnalyzationTable[__AnalyzeExpressionTable.Index].comment := ''; \r\n");
					_sbInitFlagCode.Append("\tSFCErrorAnalyzationTable[__AnalyzeExpressionTable.Index].value := FALSE; \r\n");
					_sbInitFlagCode.Append("\tSFCErrorAnalyzationTable[__AnalyzeExpressionTable.Index].failed := FALSE; \r\n");
					_sbInitFlagCode.Append("END_FOR\r\n");
				}
			}
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)0, (ushort)0))
			{
				if (FlagUsed((Flags)1))
				{
					if (FlagUsed((Flags)2))
					{
						_sbInitResetFlag.AppendFormat("IF SFCInit OR SFCReset THEN\r\n");
						_sbInitResetFlag.Append(_sbInitFlagCode);
						_sbInitResetFlag.AppendFormat("\tIF SFCInit THEN\r\n");
						_sbInitResetFlag.AppendFormat("\t\tRETURN;\r\n");
						_sbInitResetFlag.AppendFormat("\tEND_IF\r\n");
						_sbInitResetFlag.AppendFormat("END_IF\r\n");
					}
					else
					{
						_sbInitResetFlag.AppendFormat("IF SFCInit THEN\r\n");
						_sbInitResetFlag.Append(_sbInitFlagCode);
						_sbInitResetFlag.AppendFormat("\tRETURN;\r\n");
						_sbInitResetFlag.AppendFormat("END_IF\r\n");
					}
				}
				else if (FlagUsed((Flags)2))
				{
					_sbInitResetFlag.AppendFormat("IF SFCReset THEN\r\n");
					_sbInitResetFlag.Append(_sbInitFlagCode);
					_sbInitResetFlag.AppendFormat("END_IF\r\n");
				}
			}
		}
		bool flag = APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0);
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)0, (ushort)0))
		{
			if (FlagUsed((Flags)1))
			{
				if (FlagUsed((Flags)2))
				{
					_sbInitResetFlag.AppendFormat("IF SFCInit OR SFCReset THEN\r\n");
					_sbInitResetFlag.Append(_sbInitFlagCode);
					if (_sbCallLocalActionsToInit.Length > 0)
					{
						_sbInitResetFlag.Append(_sbCallLocalActionsToInit);
					}
					if (flag)
					{
						_sbInitResetFlag.AppendFormat("\tIF SFCInit OR __InitLocalActions THEN\r\n");
						_sbInitResetFlag.Append("\t\t__InitLocalActions := FALSE;\r\n");
					}
					else
					{
						_sbInitResetFlag.AppendFormat("\tIF SFCInit THEN\r\n");
					}
					_sbInitResetFlag.AppendFormat("\t\tRETURN;\r\n");
					_sbInitResetFlag.AppendFormat("\tEND_IF\r\n");
					_sbInitResetFlag.AppendFormat("END_IF\r\n");
				}
				else
				{
					_sbInitResetFlag.AppendFormat("IF SFCInit THEN\r\n");
					_sbInitResetFlag.Append(_sbInitFlagCode);
					if (_sbCallLocalActionsToInit.Length > 0)
					{
						_sbInitResetFlag.Append(_sbCallLocalActionsToInit);
					}
					if (flag)
					{
						_sbInitResetFlag.Append("\t__InitLocalActions := FALSE;\r\n");
					}
					_sbInitResetFlag.AppendFormat("\tRETURN;\r\n");
					_sbInitResetFlag.AppendFormat("END_IF\r\n");
				}
			}
			else if (FlagUsed((Flags)2))
			{
				_sbInitResetFlag.AppendFormat("IF SFCReset THEN\r\n");
				_sbInitResetFlag.Append(_sbInitFlagCode);
				if (_sbCallLocalActionsToInit.Length > 0)
				{
					_sbInitResetFlag.Append(_sbCallLocalActionsToInit);
				}
				if (flag)
				{
					_sbInitResetFlag.AppendFormat("IF __InitLocalActions THEN\r\n");
					_sbInitResetFlag.Append("\t__InitLocalActions := FALSE;\r\n");
					_sbInitResetFlag.AppendFormat("\tRETURN;\r\n");
					_sbInitResetFlag.AppendFormat("END_IF\r\n");
				}
				_sbInitResetFlag.AppendFormat("END_IF\r\n");
			}
		}
		if (FlagUsed((Flags)4))
		{
			_sbPauseFlag.AppendFormat("IF SFCPause THEN\r\n");
			if (FlagUsed((Flags)5))
			{
				_sbPauseFlag.AppendFormat("\tSFCError := FALSE;\r\n");
			}
			if (FlagUsed((Flags)7))
			{
				_sbPauseFlag.AppendFormat("\tSFCErrorStep := '';\r\n");
			}
			if (FlagUsed((Flags)8))
			{
				_sbPauseFlag.AppendFormat("\tSFCErrorPOU := '';\r\n");
			}
			_sbPauseFlag.Append(_sbPauseFlagCode);
			_sbPauseFlag.AppendFormat("\tRETURN;\r\n");
			_sbPauseFlag.AppendFormat("END_IF\r\n");
		}
		if (FlagUsed((Flags)3) && FlagUsed((Flags)5))
		{
			_sbPauseFlag.AppendFormat("IF SFCQuitError THEN\r\n");
			_sbPauseFlag.AppendFormat("\tSFCError := FALSE;\r\n");
			if (FlagUsed((Flags)7))
			{
				_sbPauseFlag.AppendFormat("\tSFCErrorStep := '';\r\n");
			}
			if (FlagUsed((Flags)8))
			{
				_sbPauseFlag.AppendFormat("\tSFCErrorPOU := '';\r\n");
			}
			_sbPauseFlag.Append(_sbPauseFlagCode);
			_sbPauseFlag.AppendFormat("\tRETURN;\r\n");
			_sbPauseFlag.AppendFormat("END_IF\r\n");
		}
		if (FlagUsed((Flags)6))
		{
			_sbTransFlag.AppendFormat("SFCTrans := FALSE;\r\n");
		}
	}

	private bool FlagUsed(Flags flag)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		return _property.GetFlagData(flag).Use;
	}

	private void AddFlagMessages(LStringBuilder sb, Flags flag)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		if (FlagUsed(flag))
		{
			string text = FlagDefinition.FLAGS_VARIABLE[flag];
			string text2 = FlagDefinition.FLAGS_VARIABLE_TYPE[flag];
			sb.AppendFormat("{{IF defined(variable:{0})}}\r\n", text);
			sb.AppendFormat("\t{{IF NOT hastype(variable:{0}, {1}, FALSE)}}\r\n\t\t", text, text2);
			sb.Append(Common.GetCompileErrorPragma("Error.ImpVarHasWrongType", text, text2));
			sb.AppendFormat("\t\t;\r\n\t{{END_IF}}\r\n");
			sb.AppendFormat("{{ELSE}}\r\n\t");
			sb.Append(Common.GetCompileErrorPragma("Error.ImpVarNotDefined", text));
			sb.AppendFormat("\t;\r\n{{END_IF}}\r\n");
		}
		else
		{
			string text3 = FlagDefinition.FLAGS_VARIABLE[flag];
			sb.AppendFormat("{{IF defined(variable:{0})}}\r\n", text3);
			sb.AppendFormat("\t{{IF NOT hasattribute(variable:{0}, 'ignore-duplicate')}}\r\n", text3);
			sb.Append(Common.GetCompileWarningPragma("Warning.ImpVarDisabled", text3));
			sb.AppendFormat("\t\t;\r\n\t{{END_IF}}\r\n");
			sb.AppendFormat("{{END_IF}}\r\n");
		}
	}
}
