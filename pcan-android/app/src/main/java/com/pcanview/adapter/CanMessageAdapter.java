package com.pcanview.adapter;

import android.graphics.Color;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;

import androidx.annotation.NonNull;
import androidx.recyclerview.widget.RecyclerView;

import com.pcanview.R;
import com.pcanview.driver.CanMessage;

import java.util.ArrayList;
import java.util.List;

/**
 * RecyclerView adapter for CAN message trace display.
 * Shows messages in a table-like format similar to BusMaster / PCAN-View.
 */
public class CanMessageAdapter extends RecyclerView.Adapter<CanMessageAdapter.ViewHolder> {

    private final List<CanMessage> messages = new ArrayList<>();
    private int maxMessages = 5000;
    private boolean autoScroll = true;
    private RecyclerView recyclerView;
    private int filterCanId = -1; // -1 = no filter

    public CanMessageAdapter() {}

    @Override
    public void onAttachedToRecyclerView(@NonNull RecyclerView rv) {
        super.onAttachedToRecyclerView(rv);
        this.recyclerView = rv;
    }

    @NonNull
    @Override
    public ViewHolder onCreateViewHolder(@NonNull ViewGroup parent, int viewType) {
        View view = LayoutInflater.from(parent.getContext())
                .inflate(R.layout.item_can_message, parent, false);
        return new ViewHolder(view);
    }

    @Override
    public void onBindViewHolder(@NonNull ViewHolder holder, int position) {
        CanMessage msg = messages.get(position);

        holder.tvNumber.setText(String.valueOf(position + 1));
        holder.tvTimestamp.setText(msg.getTimestampFormatted());
        holder.tvId.setText(msg.getIdHex());
        holder.tvType.setText(msg.getTypeString());
        holder.tvDlc.setText(String.valueOf(msg.getDlc()));
        holder.tvData.setText(msg.getDataHex());
        holder.tvDir.setText(msg.isTx() ? "TX" : "RX");

        // Color coding: TX = blue tint, RX = default
        if (msg.isTx()) {
            holder.itemView.setBackgroundColor(Color.parseColor("#E3F2FD"));
            holder.tvDir.setTextColor(Color.parseColor("#1565C0"));
        } else {
            holder.itemView.setBackgroundColor(Color.TRANSPARENT);
            holder.tvDir.setTextColor(Color.parseColor("#2E7D32"));
        }

        // Alternating row colors for readability
        if (!msg.isTx() && position % 2 == 0) {
            holder.itemView.setBackgroundColor(Color.parseColor("#F5F5F5"));
        }
    }

    @Override
    public int getItemCount() {
        return messages.size();
    }

    /**
     * Add a message to the trace. Thread-safe via post to UI.
     */
    public void addMessage(CanMessage message) {
        // Apply filter
        if (filterCanId >= 0 && message.getId() != filterCanId) return;

        messages.add(message);

        // Trim old messages if over limit
        if (messages.size() > maxMessages) {
            int removeCount = messages.size() - maxMessages;
            messages.subList(0, removeCount).clear();
            notifyDataSetChanged();
        } else {
            notifyItemInserted(messages.size() - 1);
        }

        // Auto-scroll to bottom
        if (autoScroll && recyclerView != null) {
            recyclerView.scrollToPosition(messages.size() - 1);
        }
    }

    /**
     * Clear all messages.
     */
    public void clear() {
        messages.clear();
        notifyDataSetChanged();
    }

    public int getMessageCount() {
        return messages.size();
    }

    public void setMaxMessages(int max) {
        this.maxMessages = max;
    }

    public void setAutoScroll(boolean autoScroll) {
        this.autoScroll = autoScroll;
    }

    public boolean isAutoScroll() {
        return autoScroll;
    }

    /**
     * Set CAN ID filter. Pass -1 to disable filter.
     */
    public void setFilterCanId(int canId) {
        this.filterCanId = canId;
    }

    public int getFilterCanId() {
        return filterCanId;
    }

    public List<CanMessage> getMessages() {
        return new ArrayList<>(messages);
    }

    static class ViewHolder extends RecyclerView.ViewHolder {
        final TextView tvNumber;
        final TextView tvTimestamp;
        final TextView tvDir;
        final TextView tvId;
        final TextView tvType;
        final TextView tvDlc;
        final TextView tvData;

        ViewHolder(@NonNull View itemView) {
            super(itemView);
            tvNumber = itemView.findViewById(R.id.tv_number);
            tvTimestamp = itemView.findViewById(R.id.tv_timestamp);
            tvDir = itemView.findViewById(R.id.tv_dir);
            tvId = itemView.findViewById(R.id.tv_id);
            tvType = itemView.findViewById(R.id.tv_type);
            tvDlc = itemView.findViewById(R.id.tv_dlc);
            tvData = itemView.findViewById(R.id.tv_data);
        }
    }
}
