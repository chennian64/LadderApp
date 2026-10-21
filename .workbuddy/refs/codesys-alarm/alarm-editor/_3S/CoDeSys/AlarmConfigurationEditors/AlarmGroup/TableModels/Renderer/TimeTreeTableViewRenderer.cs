using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;

internal sealed class TimeTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer
{
	private IConverterFromIEC _converterFromIEC;

	internal TimeTreeTableViewRenderer(int iMinWidth)
		: base(iMinWidth, bDisabled: false)
	{
		_converterFromIEC = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetConverterFromIEC();
	}

	private bool IsSupported(TreeTableViewNode node)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Invalid comparison between I4 and Unknown
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Invalid comparison between I4 and Unknown
		object obj = node.CellValues[1];
		IObservationType val = (IObservationType)((obj is IObservationType) ? obj : null);
		if (val != null && (5 == (int)val.Type || 6 == (int)val.Type))
		{
			return false;
		}
		return true;
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (!IsSupported(node))
		{
			return false;
		}
		if (node.CellValues[nColumnIndex] is string)
		{
			string text = (string)node.CellValues[nColumnIndex];
			if (string.IsNullOrEmpty(text))
			{
				return false;
			}
			try
			{
				_converterFromIEC.GetDuration(text);
				return false;
			}
			catch (FormatException)
			{
				return true;
			}
		}
		return true;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view != null)
		{
			string text = null;
			Brush brush = null;
			if (IsSupported(node))
			{
				text = node.CellValues[nColumnIndex] as string;
				brush = GetForeColorBrush(node, nColumnIndex);
			}
			else
			{
				text = Strings.NotAvailable_Text;
				brush = ProblemIndicatingTreeTableViewRenderer.ProblemIndicatingBrush;
			}
			if (text != null)
			{
				Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
				string truncatedText = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(text, bounds.Width, view.Font);
				g.DrawString(truncatedText, view.Font, brush, bounds.Left, bounds.Top);
				DrawCellProblemIndicating(node, nColumnIndex, g);
			}
			brush.Dispose();
		}
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is string result))
		{
			return string.Empty;
		}
		return result;
	}
}
