using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ParameterModel : AbstractTreeTableModel
{
	private LDictionary<string, SectionNode> _sectionNodes = new LDictionary<string, SectionNode>();

	private IDictionary<ICFCParameter2, ICFCWatchBox> _parameters;

	private ICFCParameterPresenter _presenter;

	private SortOrder _sortOrder;

	private int _sortColumn;

	public Guid ObjectGuid { get; private set; }

	public int ProjectHandle { get; private set; }

	internal SortOrder SortOrder => _sortOrder;

	internal int SortColumn => _sortColumn;

	internal ICFCParameterPresenter Presenter => _presenter;

	public ParameterModel(IDictionary<ICFCParameter2, ICFCWatchBox> parameters, ICFCParameterPresenter presenter)
	{
		if (parameters == null)
		{
			throw new ArgumentNullException("parameters");
		}
		_parameters = parameters;
		bool bEditable = !parameters.Values.Any((ICFCWatchBox p) => p != null);
		ObjectGuid = Guid.Empty;
		ProjectHandle = -1;
		base.UnderlyingModel.AddColumn(Strings.Parameter, HorizontalAlignment.Left, IconLabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Type, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Value, HorizontalAlignment.Left, WatchBoxTreeTableViewRenderer.WatchBoxLabel, ParameterValueEditor.Singleton, bEditable);
		base.UnderlyingModel.AddColumn(Strings.InitialValue, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Min, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Max, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Unit, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.Description, HorizontalAlignment.Left, LabelTreeTableViewRenderer.NormalString, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		_presenter = presenter;
		Refill();
	}

	private SectionNode GetOrCreateSectionNode(string section)
	{
		if (string.IsNullOrEmpty(section))
		{
			return null;
		}
		if (!_sectionNodes.ContainsKey(section))
		{
			SectionNode sectionNode = new SectionNode(this, null, section);
			base.UnderlyingModel.AddRootNode(sectionNode);
			_sectionNodes[section] = sectionNode;
		}
		return _sectionNodes[section];
	}

	public LDictionary<long, string> GetChangedParameters()
	{
		LDictionary<long, string> result = new LDictionary<long, string>();
		for (int i = 0; i < base.UnderlyingModel.Sentinel.ChildCount; i++)
		{
			ITreeTableNode child = base.UnderlyingModel.Sentinel.GetChild(i);
			GetChangedParametersRec(child, result);
		}
		return result;
	}

	private void GetChangedParametersRec(ITreeTableNode node, IDictionary<long, string> result)
	{
		if (node is ParameterNode)
		{
			ParameterNode parameterNode = node as ParameterNode;
			if ((string.IsNullOrEmpty(((ICFCParameter)parameterNode.Parameter).Value) ? string.Empty : ((ICFCParameter)parameterNode.Parameter).Value) != parameterNode.NewValue)
			{
				result[((ICFCItem)parameterNode.Parameter).Id] = parameterNode.NewValue;
			}
		}
		if (node.HasChildren)
		{
			for (int i = 0; i < node.ChildCount; i++)
			{
				ITreeTableNode child = node.GetChild(i);
				GetChangedParametersRec(child, result);
			}
		}
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
		ProjectHandle = nProjectHandle;
		ObjectGuid = objectGuid;
	}

	internal void Sort(int column, SortOrder order)
	{
		_sortColumn = column;
		_sortOrder = order;
		if (_sortOrder != 0)
		{
			base.UnderlyingModel.Sort(null, bRecursive: true, new ParameterListComparer(SortColumn, SortOrder));
		}
	}

	private void Refill()
	{
		base.UnderlyingModel.ClearRootNodes();
		_sectionNodes.Clear();
		int num = 0;
		foreach (KeyValuePair<ICFCParameter2, ICFCWatchBox> parameter in _parameters)
		{
			SectionNode orCreateSectionNode = GetOrCreateSectionNode(parameter.Key.Category);
			ParameterNode parameterNode = new ParameterNode(this, parameter.Key, num, parameter.Value);
			if (orCreateSectionNode != null)
			{
				parameterNode.Parent = orCreateSectionNode;
				orCreateSectionNode.AddChildNode(parameterNode);
			}
			else
			{
				base.UnderlyingModel.AddRootNode(parameterNode);
			}
			num++;
		}
	}
}
