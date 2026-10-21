using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ImagePool;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

public sealed class DisplayOptionsTreeTableModel : AbstractTreeTableModel
{
	internal delegate void DisplayOptionsEventHandler(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value);

	private sealed class MinimumWidthLabelTreeTableViewRenderer : ColumnWidthPreservingTreeTableRenderer
	{
		private int _iMinWidth;

		internal MinimumWidthLabelTreeTableViewRenderer(int iMinWidth)
			: base(bPathEllipses: false)
		{
			_iMinWidth = iMinWidth;
		}

		public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
		{
			if (IsStoredColumnWidthAvailable(node, nColumnIndex))
			{
				return base.GetPreferredWidth(node, nColumnIndex, g);
			}
			int preferredWidth = base.GetPreferredWidth(node, nColumnIndex, g);
			if (_iMinWidth < preferredWidth)
			{
				return preferredWidth;
			}
			return _iMinWidth;
		}
	}

	private sealed class MinimumWidthColorLabelTreeTableViewRenderer : ColorLabelTreeTableViewRenderer
	{
		private const int MIN_WIDTH = 200;

		internal MinimumWidthColorLabelTreeTableViewRenderer()
			: base(bPathEllipses: false)
		{
		}

		public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
		{
			int preferredWidth = base.GetPreferredWidth(node, nColumnIndex, g);
			if (200 < preferredWidth)
			{
				return preferredWidth;
			}
			return 200;
		}

		public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
		{
			if (node != null && node.CellValues[nColumnIndex] is Color)
			{
				base.DrawCell(node, nColumnIndex, g);
			}
		}
	}

	private int _iRowCount;

	private AcknowledgeMethod _acknowledgeMethod;

	private AlarmState[] _states;

	internal DisplayOptionsTreeTableNode[] Nodes
	{
		get
		{
			int childCount = base.UnderlyingModel.Sentinel.ChildCount;
			DisplayOptionsTreeTableNode[] array = new DisplayOptionsTreeTableNode[childCount];
			for (int i = 0; i < childCount; i++)
			{
				array[i] = (DisplayOptionsTreeTableNode)base.UnderlyingModel.Sentinel.GetChild(i);
			}
			return array;
		}
	}

	internal event DisplayOptionsEventHandler DisplayOptionsChanged;

	internal DisplayOptionsTreeTableModel(AcknowledgeMethod acknowledgeMethod, int iProjectHandle, Guid applObjectGuid, Guid objectGuid)
		: this(acknowledgeMethod, null, iProjectHandle, applObjectGuid, objectGuid)
	{
	}//IL_0001: Unknown result type (might be due to invalid IL or missing references)


	internal DisplayOptionsTreeTableModel(AcknowledgeMethod acknowledgeMethod, IAlarmClassObject alarmClassObject, int iProjectHandle, Guid applObjectGuid, Guid objectGuid)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0126: Unknown result type (might be due to invalid IL or missing references)
		_acknowledgeMethod = acknowledgeMethod;
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableAlarmState_Title, HorizontalAlignment.Left, new MinimumWidthLabelTreeTableViewRenderer(170), TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableFont_Title, HorizontalAlignment.Left, new ColoredFontViewRenderer(bPathEllipses: false), new ColoredFontTreeTableViewEditor(), bEditable: true);
		ColorTreeTableViewEditor editor = new ColorTreeTableViewEditor(bAllowAdditionalColors: true, bAllowEmptyColor: true);
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableBackgroundColor_Title, HorizontalAlignment.Left, new MinimumWidthColorLabelTreeTableViewRenderer(), editor, bEditable: true);
		Guid guid = applObjectGuid;
		bool flag = true;
		if (Guid.Empty.Equals(guid))
		{
			guid = objectGuid;
			flag = false;
		}
		ITreeTableViewRenderer treeTableViewRenderer = APEnvironment.CreateImagePoolItemTreeTableViewRenderer();
		ITreeTableViewRenderer renderer = treeTableViewRenderer as ITreeTableViewRenderer;
		IImagePoolItemTreeTableViewRenderer val = (IImagePoolItemTreeTableViewRenderer)((treeTableViewRenderer is IImagePoolItemTreeTableViewRenderer) ? treeTableViewRenderer : null);
		if (val != null)
		{
			val.MinimumWidth = 120;
			val.Initialize(iProjectHandle, guid, flag);
		}
		ITreeTableViewEditor treeTableViewEditor = APEnvironment.CreateImagePoolItemTreeTableViewEditor();
		ITreeTableViewEditor editor2 = treeTableViewEditor as ITreeTableViewEditor;
		IImagePoolItemTreeTableViewEditor val2 = (IImagePoolItemTreeTableViewEditor)((treeTableViewEditor is IImagePoolItemTreeTableViewEditor) ? treeTableViewEditor : null);
		if (val2 != null)
		{
			val2.Initialize(iProjectHandle, guid, flag);
		}
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableBitmap_Title, HorizontalAlignment.Left, renderer, editor2, bEditable: true);
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableTransparent_Title, HorizontalAlignment.Center, new CheckBoxTreeTableViewRenderer(), new CheckBoxTreeTableViewEditor(), bEditable: true);
		base.UnderlyingModel.AddColumn(Strings.DisplayModeTableTransparentColor_Title, HorizontalAlignment.Left, new MinimumWidthColorLabelTreeTableViewRenderer(), editor, bEditable: true);
		IAlarmStateGraph val3 = APEnvironment.AlarmStateGraphFactory.CreateInstance(acknowledgeMethod);
		_states = val3.States;
		_iRowCount = 0;
		if (_states == null)
		{
			return;
		}
		for (int i = 0; i < _states.Length; i++)
		{
			if (_states[i])
			{
				IDisplayOptions displayOptions = null;
				if (alarmClassObject != null)
				{
					displayOptions = alarmClassObject.GetDisplayOptions(_states[i]);
				}
				DisplayOptionsTreeTableNode node = new DisplayOptionsTreeTableNode(displayOptions, _states[i], this);
				base.UnderlyingModel.AddRootNode(node);
				_iRowCount++;
			}
		}
	}

	internal void Merge(DisplayOptionsTreeTableModel other)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		Dictionary<AlarmState, IDisplayOptions> dictionary = new Dictionary<AlarmState, IDisplayOptions>();
		DisplayOptionsTreeTableNode[] nodes = other.Nodes;
		if (nodes == null)
		{
			return;
		}
		for (int i = 0; i < nodes.Length; i++)
		{
			dictionary.Add(nodes[i].State, nodes[i].DisplayOptions);
		}
		nodes = Nodes;
		if (nodes == null)
		{
			return;
		}
		for (int j = 0; j < nodes.Length; j++)
		{
			IDisplayOptions value = null;
			if (dictionary.TryGetValue(nodes[j].State, out value))
			{
				nodes[j].DisplayOptions = value;
			}
		}
	}

	internal void RaiseChanged(DisplayOptionsTreeTableNode node)
	{
		base.RaiseChanged(new TreeTableModelEventArgs(base.Sentinel, base.Sentinel.GetIndex(node), node));
	}

	internal void RaiseDisplayOptionsChanged(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.DisplayOptionsChanged != null)
		{
			this.DisplayOptionsChanged(node, iRow, iCol, value);
		}
	}
}
